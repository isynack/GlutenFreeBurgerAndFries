#include "demo_course.h"
#ifdef __XC16__
#include <xc.h>
#else
#include <time.h>
#endif

/*
 * Course: a staircase of rolled platforms down a gentle hill. The ball never
 * moves in z. Everything else scrolls toward it and also rises along the
 * hill, so each platform meets the ball at the same height.
 *
 * Platform (pad) layout, in 12 px tiles:  [ flat ... ][ ramp x3 ]  gap  [ next pad ]
 *
 *  - A pad is plain data (position, roll, length) that advances by exactly the
 *    amount the physics engine moves scrolling objects each tick.
 *  - The ball is held on the pad's surface here (flat top, then the ramp
 *    wedge, both following the roll) by writing the ball's velocity before
 *    tick_physics(). Physics integrates gravity and moves the ball and the
 *    coins. It does not collide the ball with platforms because
 *    collision_check() cannot be relied on for that: it only sees a resting
 *    sphere when the box origin is close, so a ball dropped near a rolled
 *    box's end falls through it about one time in eight, and RAMP
 *    ignores roll and loses a ball on a slope. Leaving the wedge the ball
 *    keeps its velocity and gravity does the rest.
 *  - Gap length is simulated with the same integer integrator the physics
 *    uses, so the ball always clears the next pad's front edge and lands on
 *    its flat part (see jump_window).
 */

#define PX32(px) ((int32_t)(px) * FP_SCALE)

#define PAD_HALF_W 15   /* px, half the platform width */
#define SLAB_HALF_H 8   /* px, drawn half thickness */
#define TILE_LEN 12     /* px, pads are built from these */
#define RAMP_TILES 3
#define RAMP_LEN (RAMP_TILES * TILE_LEN)
#define PAD_MAX 4
#define COURSE_COINS 6
#define BALL_R 3
#define ROLL_MAX DEG_TO_ANGLE(8)

/* The hill drops 1 px for every 2^SLOPE_SHIFT px of distance. Objects rise by
 * speed >> SLOPE_SHIFT per tick (remainder carried) to stay on it. */
#define SLOPE_SHIFT 4
#define PLANE_Y 3 /* px, platform top at the ball's feet (pad 0 centre) */

#define SPAWN_AHEAD 230  /* px, keep pads planned this far ahead */
#define COIN_AHEAD 120   /* px, put a pad's coins out when it gets this close */
#define GONE_BEHIND (-60)
#define COIN_BEHIND (-20)
/* A ball that ends a tick this far below a surface was not caught by it: it
 * hit the front of the platform. */
#define SNAP_MAX PX32(4)

#define GAP_MIN 8   /* px */
#define GAP_MAX 200
#define LATERAL_MAX 18 /* px, how far platforms wander from the centre line */
#define STEER_MAX 27   /* fp/tick, steering the plan relies on. Full stick in main.c
                          gives 30; this leaves some margin */

typedef struct {
    int16_t z;         /* front edge */
    int16_t y;         /* top surface at the centre line, y down */
    int16_t x;         /* centre line */
    angle_t roll;
    int16_t tan;       /* tan(roll), Q14 */
    uint8_t tiles;     /* length in tiles, the last RAMP_TILES are the ramp */
    uint8_t ramp_h;    /* px */
    uint16_t seed;     /* coin layout */
    int16_t apex_x, apex_dz, apex_h; /* arc coin: x, z past the far end, height */
    bool coins_out;
} Pad;

static Pad pads[PAD_MAX];
static uint8_t npads;
static ObjectRef coins[COURSE_COINS];
static uint16_t rng;
static bool seeded;
static uint16_t rise_acc;
static int16_t rise, last_rise;
static bool carried; /* the ball is being held on a surface */

/* debug only: generator fell back to a pad the ball may not be able to reach */
static uint16_t fallbacks;

static uint16_t random_word(void) {
    rng ^= (uint16_t)(rng << 7);
    rng ^= (uint16_t)(rng >> 9);
    rng ^= (uint16_t)(rng << 8);
    return rng;
}

static int32_t mul_q14(int32_t v, int32_t q) { return (v * q) >> 14; }

static int16_t roll_tan(angle_t roll) {
    return (int16_t)(((int32_t)fp_sin(roll) * 16384L) / fp_cos(roll));
}

static int32_t pad_len(const Pad *p) { return PX32(p->tiles * TILE_LEN); }
static int32_t pad_flat(const Pad *p) { return PX32((p->tiles - RAMP_TILES) * TILE_LEN); }

/* y of the pad's top surface at world x */
static int32_t surface_y(const Pad *p, int32_t x) {
    return p->y + mul_q14(x - p->x, p->tan);
}

/* Sphere centre height above the surface, along y: r * sqrt(1 + slope^2),
 * slope being the roll's plus the ramp's. */
static int32_t ball_lift(const Pad *p, bool on_ramp) {
    int32_t m = on_ramp ? (int32_t)p->ramp_h * 16384 / RAMP_LEN : 0;
    int32_t extra = PX32(BALL_R) * ((m * m + (int32_t)p->tan * p->tan) >> 14) >> 15;
    return PX32(BALL_R) + extra;
}

/* Lowest y the ball centre may have at (bx, bz) if it is over this pad */
static bool support_target(const Pad *p, int32_t bx, int32_t bz, int32_t *ty) {
    int32_t t = bz - p->z;
    int32_t dx = bx - p->x;
    if (t < 0 || t > pad_len(p) || dx > PX32(PAD_HALF_W) || -dx > PX32(PAD_HALF_W))
        return false;
    int32_t r = t - pad_flat(p);
    int32_t h = r > 0 ? PX32(p->ramp_h) * r / PX32(RAMP_LEN) : 0;
    *ty = surface_y(p, bx) - h - ball_lift(p, r > 0);
    return true;
}

/* ---- jump planning ---------------------------------------------------- */

typedef struct {
    int16_t lo, hi;      /* px, gaps that work */
    int16_t apex_dz;     /* fp, apex past the ramp end */
    int16_t apex_h;      /* fp, ball centre above the pad's top at the apex */
} Window;

/*
 * Fly the ball off the end of a ramp at `speed` and find the gaps it can
 * cross. Heights are relative to the launching pad's top surface, in the
 * frame that moves with the pads: the ball drifts forward at `speed`, the
 * next pad's top is lower by the hill drop, and gravity is the physics one.
 *
 *  - Off the ramp the ball keeps the ramp's rise rate (H / length * speed).
 *  - At the tick the next pad's front face reaches the ball (a radius ahead,
 *    plus one tick of slop) the ball must be above that pad's top by
 *    MARGIN plus `u2`, the worst height difference two rolled surfaces can
 *    have at the same x.
 *  - Landing, on a surface u2 lower than expected, must be on the flat part.
 */
#define MARGIN PX32(2)
static bool jump_window(int16_t speed, uint8_t ramp_h, int16_t len_a, int16_t len_b,
                        int16_t flat_b, int32_t u2, Window *w) {
    int32_t h0 = PX32(ramp_h) + PX32(BALL_R) + 13;
    int32_t v0 = PX32(ramp_h) * speed / PX32(RAMP_LEN);
    bool found = false;
    w->lo = w->hi = 0;

    int32_t h = h0, v = v0, dz = 0, best = h0, best_dz = 0;
    for (uint16_t t = 0; t < 400 && v > 0; ++t) {
        v -= GRAVITY;
        h += v;
        dz += speed;
        if (h > best) {
            best = h;
            best_dz = dz;
        }
    }
    w->apex_dz = (int16_t)best_dz;
    w->apex_h = (int16_t)best;

    for (int16_t gap = GAP_MIN; gap <= GAP_MAX; gap = (int16_t)(gap + 4)) {
        int32_t drop = (((int32_t)len_a + len_b) / 2 + gap) * (FP_SCALE >> SLOPE_SHIFT);
        int32_t edge_dz = PX32(gap - BALL_R) + speed;
        bool edge = false, clear = false;
        int32_t land = -1;
        h = h0;
        v = v0;
        dz = 0;
        for (uint16_t t = 0; t < 600; ++t) {
            v -= GRAVITY;
            h += v;
            dz += speed;
            int32_t bottom = h - PX32(BALL_R);
            if (!edge && dz >= edge_dz) {
                edge = true;
                clear = bottom >= -drop + u2 + MARGIN;
            }
            if (dz > PX32(gap) && bottom <= -drop - u2) {
                land = dz - PX32(gap);
                break;
            }
        }
        bool ok = edge && clear && land >= 0 && land <= PX32(flat_b - 6);
        if (ok) {
            if (!found)
                w->lo = gap;
            w->hi = gap;
            found = true;
        } else if (found) {
            break;
        }
    }
    return found && w->hi >= GAP_MIN + 4;
}

/* ---- pads ------------------------------------------------------------- */

static uint8_t ramp_height(int16_t speed) {
    int16_t h = (int16_t)(12 - (speed - LEVEL_BASE_SPEED) / 16);
    return (uint8_t)(h < 4 ? 4 : h);
}

static int16_t cur_speed(void) {
    int16_t s = physics_get_scroll_speed();
    return s < LEVEL_BASE_SPEED ? LEVEL_BASE_SPEED : s;
}

static angle_t random_roll(void) {
    int32_t r = (int32_t)(random_word() % (2u * ROLL_MAX + 1u)) - ROLL_MAX;
    return (angle_t)(int16_t)r;
}

static int32_t plane_y(int32_t z) { return PX32(PLANE_Y) + (z >> SLOPE_SHIFT); }

static void init_pad(Pad *p, int32_t z, int32_t x, angle_t roll, uint8_t tiles, uint8_t ramp_h) {
    p->z = (int16_t)z;
    p->x = (int16_t)x;
    p->roll = roll;
    p->tan = roll_tan(roll);
    p->tiles = tiles;
    p->ramp_h = ramp_h;
    p->seed = random_word();
    p->coins_out = false;
    p->apex_x = p->x;
    p->apex_dz = 0;
    p->apex_h = 0;
    p->y = (int16_t)plane_y(z + pad_len(p) / 2);
}

/* Plan the pad after the last one and place it. */
static void add_pad(void) {
    Pad *prev = &pads[npads - 1];
    Pad *p = &pads[npads];
    int16_t speed = cur_speed();
    uint8_t h = ramp_height(speed);
    uint8_t flat_tiles = (uint8_t)(4 + random_word() % 3u);
    angle_t roll = random_roll();
    Window w = {0, 0, 0, 0};
    bool ok = false;
    for (uint8_t attempt = 0; attempt < 3 && !ok; ++attempt) {
        if (attempt) {
            /* Give up on the roll, then on a short pad */
            roll = 0;
            flat_tiles = (uint8_t)(flat_tiles + 1);
        }
        int32_t tan_b = roll_tan(roll);
        int32_t tan_a = prev->tan;
        int32_t u2 = PX32(PAD_HALF_W - 3) *
                     ((tan_a < 0 ? -tan_a : tan_a) + (tan_b < 0 ? -tan_b : tan_b)) >> 14;
        ok = jump_window(speed, prev->ramp_h, (int16_t)(prev->tiles * TILE_LEN),
                         (int16_t)((flat_tiles + RAMP_TILES) * TILE_LEN),
                         (int16_t)(flat_tiles * TILE_LEN), u2, &w);
    }
    int16_t gap = w.hi;
    if (ok) {
        /* Close to the far end of what works: biggest gap, shortest landing */
        gap = (int16_t)(w.hi - 4 * (int16_t)(random_word() % 3u));
        if (gap < w.lo)
            gap = w.lo;
    } else {
        ++fallbacks;
        gap = GAP_MIN;
    }

    /* The ball can slide across by about STEER_MAX per tick, from the moment
     * it takes off: allow half of that between the pads' centre lines. */
    int32_t ticks = PX32(RAMP_LEN + gap - 6) / speed;
    int32_t reach = (STEER_MAX * ticks) / 2;
    if (reach > PX32(16))
        reach = PX32(16);
    int32_t x = prev->x + (int32_t)(random_word() % (unsigned)(2 * reach + 1)) - reach;
    if (x > PX32(LATERAL_MAX))
        x = PX32(LATERAL_MAX);
    if (x < -PX32(LATERAL_MAX))
        x = -PX32(LATERAL_MAX);

    init_pad(p, prev->z + pad_len(prev) + PX32(gap), x, roll,
             (uint8_t)(flat_tiles + RAMP_TILES), h);
    /* The previous pad's arc coin floats halfway between the two */
    prev->apex_x = (int16_t)((prev->x + p->x) / 2);
    prev->apex_dz = w.apex_dz;
    prev->apex_h = w.apex_h;
    ++npads;
}

static void coin_spot(const Pad *p, uint8_t k, Vector3 *at) {
    if (k < 3) {
        int32_t flat = pad_flat(p);
        int32_t dx = (int32_t)((p->seed >> (4 * k)) & 15u) - 8;
        at->x = (int16_t)(p->x + dx * FP_SCALE);
        at->z = (int16_t)(p->z + flat * (k + 1) / 4);
        at->y = (int16_t)(surface_y(p, at->x) - PX32(4));
    } else {
        at->x = p->apex_x;
        at->z = (int16_t)(p->z + pad_len(p) + p->apex_dz);
        at->y = (int16_t)(surface_y(p, at->x) - p->apex_h);
    }
}

static bool spawn_coin(const Vector3 *at) {
    for (uint8_t i = 0; i < COURSE_COINS; ++i) {
        if (physics_get_object_by_ref(coins[i]))
            continue;
        PhysicsObject c = {
            .object = {.state = GHOST,
                       .kind = PICKUP,
                       .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(BALL_R)}}},
            .body = {.position = *at, .velocity = {0, (int16_t)-rise, 0}}};
        coins[i] = physics_spawn_object(&c).ref;
        return object_ref_is_valid(coins[i]);
    }
    return true; /* all coin models in use: skip this one */
}

/* Keep pads planned ahead, put out coins for the near ones, retire the ones passed */
static bool service_course(void) {
    while (npads && pads[0].z + pad_len(&pads[0]) < PX32(GONE_BEHIND)) {
        for (uint8_t i = 1; i < npads; ++i)
            pads[i - 1] = pads[i];
        --npads;
    }
    while (npads < PAD_MAX && npads &&
           pads[npads - 1].z + pad_len(&pads[npads - 1]) < PX32(SPAWN_AHEAD))
        add_pad();
    for (uint8_t i = 0; i < npads; ++i) {
        Pad *p = &pads[i];
        if (p->coins_out || p->z >= PX32(COIN_AHEAD))
            continue;
        p->coins_out = true;
        for (uint8_t k = 0; k < 4; ++k) {
            Vector3 at;
            coin_spot(p, k, &at);
            if (!spawn_coin(&at))
                return false;
        }
    }
    return true;
}

/* ---- public ----------------------------------------------------------- */

bool demo_start(PlayerRef *player) {
    physics_init();
    /* Keep the stream moving across restarts even within one second. */
    if (!seeded) {
#ifdef __XC16__
        rng ^= TMR1;
#else
        rng ^= (uint16_t)time(NULL);
#endif
    }
    seeded = false;
    if (!rng)
        rng = 0xace1u;
    random_word();
    rise_acc = 0;
    rise = last_rise = 0;
    carried = false;
    fallbacks = 0;
    for (uint8_t i = 0; i < COURSE_COINS; ++i)
        coins[i] = INVALID_OBJECT_REF;

    /* Long flat start so there is time to get a feel for it */
    npads = 1;
    init_pad(&pads[0], -PX32(40), 0, 0, 12, ramp_height(LEVEL_BASE_SPEED));

    PhysicsObject ball = {
        .object = {.state = ACTIVE,
                   .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(BALL_R)}}},
        .body = {.position = {0, (int16_t)(pads[0].y - PX32(BALL_R)), 0},
                 .gravity_enabled = true}};
    *player = physics_spawn_player(&ball).ref;
    return player_ref_is_valid(*player) && service_course();
}

bool demo_prepare(PlayerRef player, int16_t steering) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball)
        return false;
    int16_t speed = physics_get_scroll_speed();
    rise_acc = (uint16_t)(rise_acc + (uint16_t)speed);
    rise = (int16_t)(rise_acc >> SLOPE_SHIFT);
    rise_acc &= (1u << SLOPE_SHIFT) - 1u;

    if (!service_course())
        return false;

    /* Coins ride the hill at the same rate */
    if (rise != last_rise) {
        last_rise = rise;
        for (uint8_t i = 0; i < COURSE_COINS; ++i)
            physics_apply_object_input(coins[i], (Vector3){0, (int16_t)-rise, 0}, 0);
    }
    /* Retire coins that were missed */
    for (uint8_t i = 0; i < COURSE_COINS; ++i) {
        const PhysicsObject *c = physics_get_object_by_ref(coins[i]);
        if (c && c->body.position.z < PX32(COIN_BEHIND)) {
            physics_despawn_object(coins[i]);
            coins[i] = INVALID_OBJECT_REF;
        }
    }
    /* Pad data follows the scrolling objects through this tick's move */
    for (uint8_t i = 0; i < npads; ++i) {
        pads[i].z = (int16_t)(pads[i].z - speed);
        pads[i].y = (int16_t)(pads[i].y - rise);
    }

    /* The ball stays at z = 0 */
    Vector3 v = ball->body.velocity;
    v.x = steering;
    v.z = (int16_t)-ball->body.position.z;
    int32_t bx = ball->body.position.x + steering;
    int32_t by = ball->body.position.y;
    bool held = false;
    for (uint8_t i = 0; i < npads; ++i) {
        int32_t target;
        if (!support_target(&pads[i], bx, 0, &target))
            continue;
        /* Take the surface's motion as the ball's own velocity while it is
         * held (the ball must not keep the velocity that put it there), and
         * catch it if the move would otherwise leave it under the surface. A
         * ball that comes down onto a pad is not held until it touches. */
        int32_t next = by + v.y + GRAVITY;
        if (carried || (next > target && next - target <= SNAP_MAX)) {
            v.y = (int16_t)(target - by - GRAVITY);
            held = true;
        }
        break;
    }
    carried = held;
    physics_apply_player_input(player, v);
    return true;
}

bool demo_crashed(PlayerRef player) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball)
        return false;
    int32_t bx = ball->body.position.x, by = ball->body.position.y;
    for (uint8_t i = 0; i < npads; ++i) {
        int32_t target;
        if (!support_target(&pads[i], bx, 0, &target))
            continue;
        /* Inside the slab: it was not caught from above */
        return by > target + SNAP_MAX && by < surface_y(&pads[i], bx) + PX32(2 * SLAB_HALF_H);
    }
    return false;
}

uint8_t demo_course_pads(CoursePad *out, uint8_t max, fp6_t z_clip) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < npads && n < max; ++i) {
        const Pad *p = &pads[i];
        int32_t z0 = p->z, z1 = p->z + pad_len(p);
        if (z1 <= z_clip)
            continue;
        if (z0 < z_clip)
            z0 = z_clip;
        CoursePad *o = &out[n++];
        /* The slab hangs from the top surface, perpendicular to it */
        int32_t s = fp_sin(p->roll), c = fp_cos(p->roll), hh = PX32(SLAB_HALF_H);
        o->center = (Vector3){(int16_t)(p->x - mul_q14(hh, s)), (int16_t)(p->y + mul_q14(hh, c)),
                              (int16_t)((z0 + z1) / 2)};
        o->half_w = PX_TO_FP(PAD_HALF_W);
        o->half_h = PX_TO_FP(SLAB_HALF_H);
        o->half_d = (fp6_t)((z1 - z0) / 2);
        o->roll = p->roll;
        int32_t zr = p->z + pad_flat(p);
        o->ramp = zr >= z_clip;
        o->ramp_base = (Vector3){p->x, p->y, (int16_t)(zr + PX32(RAMP_LEN) / 2)};
        o->ramp_h = (fp6_t)PX32(p->ramp_h);
        o->ramp_half_d = (fp6_t)(PX32(RAMP_LEN) / 2);
    }
    return n;
}

/* Test hooks */
void demo_course_seed(uint16_t seed) {
    rng = seed;
    seeded = true;
}

/* Pads the generator could not prove reachable since demo_start */
uint16_t demo_course_fallbacks(void) { return fallbacks; }
