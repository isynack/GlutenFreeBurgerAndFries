#include "demo_course.h"
#include <stddef.h>
#ifdef __XC16__
#include <xc.h>
#else
#include <time.h>
#endif

/*
 * Course: a staircase of platforms down a gentle hill. The ball never moves
 * in z. Everything else scrolls toward it and also rises along the hill, so
 * each platform meets the ball at the same height.
 *
 * Platform (pad) layout, in 12 px tiles:  [ flat ... ][ ramp x3 ]  gap  [ next pad ]
 *
 *  - Two sizes. A full pad is three lanes wide and carries moving spikes.
 *    A third-size pad is one lane wide, has no spikes, and may have a tunnel.
 *  - The ramp fills one lane: left, middle or right of a full pad.
 *  - Some full pads rotate about z while the ball is on them. The ball slides
 *    toward the low side, slower than the stick can push back.
 *  - A pad is plain data (position, roll, length) that advances by exactly the
 *    amount the physics engine moves scrolling objects each tick.
 *  - The ball is held on the pad's surface here (flat top, then the ramp
 *    wedge, both following the roll) by writing the ball's velocity before
 *    tick_physics(). Physics integrates gravity and moves the ball, coins and
 *    spikes. It does not collide the ball with platforms because
 *    collision_check() cannot be relied on for that: it only sees a resting
 *    sphere when the box origin is close, so a ball dropped near a rolled
 *    box's end falls through it about one time in eight, and RAMP
 *    ignores roll and loses a ball on a slope. Leaving the wedge the ball
 *    keeps its velocity and gravity does the rest.
 *  - Gap length is simulated with the same integer integrator the physics
 *    uses, so the ball always clears the next pad's front edge and lands on
 *    its flat part (see jump_window). The next pad's ramp lane is placed where
 *    the ball can be by then, so a ball that lands in its lane never has to
 *    cross the lanes the spikes patrol.
 */

#define PX32(px) ((int32_t)(px) * FP_SCALE)

#define FULL_HW 24      /* px, half the width of a full platform */
#define THIRD_HW 8      /* px, a third-size platform: one lane */
#define RAMP_HW 8       /* px, half the width of a ramp (a lane) */
#define LANE_OFF 16     /* px, lane centres of a full pad are -16, 0, 16 */
#define PAD_X_MAX 28    /* px, how far lanes and pad centres wander from the centre line */
#define SLAB_HALF_H 8   /* px, drawn half thickness */
#define TILE_LEN 12     /* px, pads are built from these */
#define RAMP_TILES 3
#define RAMP_LEN (RAMP_TILES * TILE_LEN)
#define PAD_MAX 5
#define COURSE_COINS 6
#define ARC_COINS 3                 /* coins in the air after each jump */
#define AIR_COIN_R 4                /* px: bigger than the others, and worth two */
#define BALL_R 3
#define ROLL_MAX DEG_TO_ANGLE(8)    /* static roll */
#define ROT_AMP DEG_TO_ANGLE(16)    /* rotating pads swing between +- this, level at the ramp */
#define ROT_FADE 60                 /* px: a rotating pad levels out over this distance before its ramp */
#define DRIFT_K 64                  /* fp/tick at base speed of slide per unit of tan(roll) */
#define OBST_MAX 4
#define OBST_R 3
#define OBST_AMP 3                  /* px, a spike patrols its lane +- this */
#define TUNNEL_H 14                 /* px, canopy height above the top */
#define TUNNEL_CLIP 8               /* px, a canopy is drawn from this far ahead of the ball */

/* The hill drops 1 px for every 2^SLOPE_SHIFT px of distance. Objects rise by
 * speed >> SLOPE_SHIFT per tick (remainder carried) to stay on it. */
#define SLOPE_SHIFT 3
#define PLANE_Y 3 /* px, platform top at the ball's feet (pad 0 centre) */

#define SPAWN_AHEAD 230  /* px, keep pads planned this far ahead */
#define COIN_AHEAD 120   /* px, put a pad's coins and spikes out when it gets this close */
#define GONE_BEHIND (-60) /* a pad goes once its air coins are this far behind too */
#define COIN_BEHIND (-20)
/* A ball that ends a tick this far below a surface was not caught by it: it
 * hit the front of the platform or the side of a ramp. */
#define SNAP_MAX PX32(4)

#define GAP_MIN 8   /* px */
#define GAP_MAX 250
/* Steering is scaled with the game's speed, so a ball slides sideways by the
 * same distance per px of forward travel at every level. The plan relies on
 * 27/32 px per px (raw steering 27, the slowest full stick in main.c, times
 * 2 at base speed). */
#define LAT_NUM 27
#define LAT_DEN 32
#define MEGA_PERCENT 25  /* chance of a ramp half as high again, for a long jump */
/* The ramp throws the ball: leaving its end the ball's upward speed is the
 * ramp's rise rate times this, so it flies a good deal further. */
#define BOOST_NUM 8
#define BOOST_DEN 5

typedef struct {
    int16_t z;         /* front edge */
    int16_t y;         /* top surface at the centre line, y down */
    int16_t x;         /* centre line */
    angle_t roll;
    int16_t tan;       /* tan(roll), Q14 */
    uint16_t phase;    /* rotating pads: roll = ROT_AMP * sin(phase) */
    int16_t rate;      /* phase per tick, 0 for a fixed pad */
    uint16_t seed;     /* coin and spike layout, 0 for no spikes */
    int16_t arc_h[ARC_COINS]; /* air coins: ball centre height above the top, 1/4, 2/4, 3/4 of the way across the gap */
    int16_t arc_to;    /* ... and the x it is heading for */
    uint8_t gap;       /* px to the next pad */
    ObjectRef anchor;  /* physics object the coins and blocks are children of */
    uint8_t tiles;     /* length in tiles, the last RAMP_TILES are the ramp */
    uint8_t ramp_h;    /* px */
    uint8_t id;
    uint8_t nspikes, spike0; /* spikes, and px of flat before the first */
    int16_t enter_x;   /* where the ball is expected to arrive */
    uint8_t tun0, tun1; /* canopy over tiles [tun0, tun1), none when equal */
    int8_t lane;       /* ramp lane: -1 left, 0 middle, 1 right (third-size pads: 0) */
    bool third;
    bool coins_out;
} Pad;

typedef struct {
    ObjectRef ref;
    uint8_t pad;       /* Pad.id it patrols */
    int16_t off;       /* lane centre, from the pad's centre line */
    uint8_t kind;      /* BLOCK_SLIDE, BLOCK_BOB or BLOCK_STATIC */
    uint16_t phase;
    int16_t rate;
} Spike;

/* physics.c has this and doesn't put it in physics.h. Blocks slide by changing their offset from the anchor. */
PhysicsObject *physics_get_object_by_ref_mut(ObjectRef ref);

static Pad pads[PAD_MAX];
static uint8_t npads, next_id;
static ObjectRef coins[COURSE_COINS];
static Spike spikes[OBST_MAX];
static uint16_t rng;
static bool seeded;
static uint16_t rise_acc;
static int16_t rise, last_rise;
static bool carried; /* the ball is being held on a surface */
static int32_t last_ramp_frac; /* how far up a wedge it was, Q14, or -1 */
static uint8_t boost_ticks;

/* debug only: generator fell back to a pad the ball may not be able to reach */
static uint16_t fallbacks;

static uint16_t random_word(void) {
    rng ^= (uint16_t)(rng << 7);
    rng ^= (uint16_t)(rng >> 9);
    rng ^= (uint16_t)(rng << 8);
    return rng;
}

static int32_t mul_q14(int32_t v, int32_t q) { return (v * q) >> 14; }
static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }

static int16_t roll_tan(angle_t roll) {
    return (int16_t)(((int32_t)fp_sin(roll) * 16384L) / fp_cos(roll));
}

static int32_t pad_len(const Pad *p) { return PX32(p->tiles * TILE_LEN); }
static int32_t pad_flat(const Pad *p) { return PX32((p->tiles - RAMP_TILES) * TILE_LEN); }
static int32_t pad_hw(const Pad *p) { return PX32(p->third ? THIRD_HW : FULL_HW); }
static int32_t lane_x(const Pad *p) { return p->x + p->lane * PX32(LANE_OFF); }
/* |tan(roll)| the pad has when the ball takes off from it. A rotating pad is level by then. */
static int32_t takeoff_tan(const Pad *p) { return p->rate ? 0 : iabs(p->tan); }
/* Sideways distance the ball can cover over a forward distance */
static int32_t reach(int32_t forward) { return forward * LAT_NUM / LAT_DEN; }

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

/* Is (bx, bz) over this pad? */
static bool over_pad(const Pad *p, int32_t bx, int32_t bz) {
    int32_t t = bz - p->z;
    return t >= 0 && t <= pad_len(p) && iabs(bx - p->x) <= pad_hw(p);
}

/* Lowest y the ball centre may have at (bx, bz) if it is over this pad */
static bool support_target(const Pad *p, int32_t bx, int32_t bz, int32_t *ty, int32_t *ramp_frac) {
    if (!over_pad(p, bx, bz))
        return false;
    int32_t r = bz - p->z - pad_flat(p);
    bool ramp = r > 0 && iabs(bx - lane_x(p)) <= PX32(RAMP_HW);
    if (ramp_frac)
        *ramp_frac = ramp ? r * 16384 / PX32(RAMP_LEN) : -1; /* how far up the wedge, Q14 */
    if (ramp) {
        /* On the wedge the height is the lane's centre line, not the tilted
         * surface at the ball's x: steering across a tilted ramp must not
         * change the launch. */
        *ty = surface_y(p, lane_x(p)) - PX32(p->ramp_h) * r / PX32(RAMP_LEN) - ball_lift(p, true);
    } else {
        *ty = surface_y(p, bx) - ball_lift(p, false);
    }
    return true;
}

/* ---- jump planning ---------------------------------------------------- */

typedef struct {
    int16_t lo, hi;      /* px, gaps that work */
} Window;

/*
 * Fly the ball off the end of a ramp at `speed` across `gap` and see whether
 * it makes it. Heights are relative to the launching pad's top surface, in the
 * frame that moves with the pads: the ball drifts forward at `speed`, the
 * next pad's top is lower by the hill drop, and gravity is the physics one.
 *
 *  - Off the ramp the ball keeps the ramp's rise rate (H / length * speed).
 *  - At the tick the next pad's front face reaches the ball (a radius ahead,
 *    plus one tick of slop) the ball must be above that pad's top by
 *    MARGIN plus `u2`, the worst height difference two tilted surfaces can
 *    have at the same x.
 *  - Landing, on a surface u2 lower than expected, must be on the flat part.
 * Returns the landing distance past the front edge (fp), or -1.
 */
#define MARGIN PX32(2)
static int32_t fly(int16_t speed, uint8_t ramp_h, int16_t len_a, int16_t len_b,
                   int16_t flat_b, int32_t u2, int16_t gap) {
    int32_t h = PX32(ramp_h) + PX32(BALL_R) + 13;
    int32_t v = PX32(ramp_h) * speed / PX32(RAMP_LEN) * BOOST_NUM / BOOST_DEN;
    int32_t dz = 0;
    int32_t drop = (((int32_t)len_a + len_b) / 2 + gap) * (FP_SCALE >> SLOPE_SHIFT);
    int32_t edge_dz = PX32(gap - BALL_R) + speed;
    bool edge = false, clear = false;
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
            int32_t land = dz - PX32(gap);
            return edge && clear && land <= PX32(flat_b - 6) ? land : -1;
        }
    }
    return -1;
}

static bool jump_window(int16_t speed, uint8_t ramp_h, int16_t len_a, int16_t len_b,
                        int16_t flat_b, int32_t u2, Window *w) {
    bool found = false;
    w->lo = w->hi = 0;

    for (int16_t gap = GAP_MIN; gap <= GAP_MAX; gap = (int16_t)(gap + 4)) {
        if (fly(speed, ramp_h, len_a, len_b, flat_b, u2, gap) >= 0) {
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

/* Where the ball is as it crosses the gap: its centre's height above the
 * launching pad's top at 1/4, 2/4 and 3/4 of the way. The air coins go there. */
static void arc_samples(int16_t speed, uint8_t ramp_h, int16_t gap, int16_t *out) {
    int32_t h = PX32(ramp_h) + PX32(BALL_R) + 13;
    int32_t v = PX32(ramp_h) * speed / PX32(RAMP_LEN) * BOOST_NUM / BOOST_DEN;
    int32_t dz = 0;
    uint8_t k = 0;
    for (uint16_t t = 0; t < 600 && k < ARC_COINS; ++t) {
        v -= GRAVITY;
        h += v;
        dz += speed;
        if (dz >= PX32(gap) * (k + 1) / (ARC_COINS + 1))
            out[k++] = (int16_t)h;
    }
    while (k < ARC_COINS)
        out[k++] = (int16_t)h;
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

static void set_roll(Pad *p, angle_t roll) {
    p->roll = roll;
    p->tan = roll_tan(roll);
}

static void init_pad(Pad *p, int32_t z, int32_t x, angle_t roll, uint8_t tiles, uint8_t ramp_h,
                     int8_t lane, bool third) {
    p->z = (int16_t)z;
    p->x = (int16_t)x;
    set_roll(p, roll);
    p->phase = 0;
    p->rate = 0;
    p->tiles = tiles;
    p->ramp_h = ramp_h;
    p->id = next_id++;
    p->tun0 = p->tun1 = 0;
    p->lane = lane;
    p->third = third;
    p->nspikes = 0;
    p->spike0 = 0;
    p->enter_x = (int16_t)x;
    p->seed = random_word();
    p->coins_out = false;
    p->arc_to = (int16_t)lane_x(p);
    p->gap = 0;
    for (uint8_t k = 0; k < ARC_COINS; ++k)
        p->arc_h[k] = 0;
    p->anchor = INVALID_OBJECT_REF;
    p->y = (int16_t)plane_y(z + pad_len(p) / 2);
}

/* Plan the pad after the last one and place it. */
static void add_pad(void) {
    Pad *prev = &pads[npads - 1];
    Pad *p = &pads[npads];
    int16_t speed = cur_speed();
    uint8_t h = ramp_height(speed);
    if (random_word() % 100u < MEGA_PERCENT)
        h = (uint8_t)(h * 3 / 2); /* a long jump */
    bool third = random_word() % 100u < 40u;
    bool rotating = random_word() % 100u < 55u;
    uint8_t flat_tiles = (uint8_t)(5 + random_word() % 3u);
    angle_t roll = 0;
    int32_t u2 = 0;
    int16_t len_a = (int16_t)(prev->tiles * TILE_LEN);
    Window w = {0, 0};
    bool ok = false;
    for (uint8_t attempt = 0; attempt < 3 && !ok; ++attempt) {
        if (attempt) {
            /* Give up on rotating and rolling, then on a short pad */
            rotating = false;
            roll = 0;
            flat_tiles = (uint8_t)(flat_tiles + 1);
        } else {
            roll = rotating ? 0 : random_roll();
        }
        /* A rotating pad is level at its ramp, but swings while the ball lands on it */
        int32_t fade = (int32_t)(flat_tiles * TILE_LEN) - 12;
        fade = fade > ROT_FADE ? 16384 : fade < 0 ? 0 : fade * 16384 / ROT_FADE;
        int32_t tan_b = rotating ? roll_tan((angle_t)mul_q14(ROT_AMP, fade)) : iabs(roll_tan(roll));
        int32_t hw_a = prev->third ? THIRD_HW : FULL_HW;
        int32_t hw_b = third ? THIRD_HW : FULL_HW;
        u2 = (PX32(hw_a - 3) * takeoff_tan(prev) + PX32(hw_b - 3) * tan_b) >> 14;
        ok = jump_window(speed, prev->ramp_h, len_a,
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
    int16_t flat_px = (int16_t)(flat_tiles * TILE_LEN);
    int32_t land = fly(speed, prev->ramp_h, len_a, (int16_t)(flat_px + RAMP_LEN), flat_px, u2, gap);
    if (land < 0)
        land = 0;

    /* Lanes. The ball slides sideways by `reach` per px of forward travel, and
     * the next pad's ramp lane is put well away from this one so it has to.
     * In flight it can cover a flight's worth and must be on the pad by the
     * time the pad's front reaches it. A third-size pad is one lane, so the
     * ball has to be in it by then. A full pad leaves the rest of its flat
     * part for the ball to get across to the lane. Only 60% of what can be
     * covered is used. */
    int32_t from = lane_x(prev);
    int32_t flight = reach(PX32(gap - BALL_R)) * 3 / 5;
    int32_t room = PX32(flat_px) - land - PX32(14);
    int32_t span = third ? flight : flight + reach(room < 0 ? 0 : room) * 3 / 5;
    if (span > PX32(26))
        span = PX32(26);
    int32_t lane = from, centre = from, arrive = from;
    int8_t side = 0;
    bool placed = false;
    for (uint8_t tries = 0; tries < 16 && !placed; ++tries) {
        int32_t d = span * (int32_t)(40 + random_word() % 61u) / 100;
        if (random_word() & 1u)
            d = -d;
        side = third ? 0 : (int8_t)((int32_t)(random_word() % 3u) - 1);
        lane = from + d;
        centre = lane - side * PX32(LANE_OFF);
        arrive = from + (d > flight ? flight : d < -flight ? -flight : d);
        placed = iabs(lane) <= PX32(PAD_X_MAX) && iabs(centre) <= PX32(PAD_X_MAX) &&
                 iabs(arrive - centre) <= PX32((third ? THIRD_HW : FULL_HW) - 3);
    }
    if (!placed) {
        side = 0;
        lane = centre = arrive = from;
    }

    init_pad(p, prev->z + pad_len(prev) + PX32(gap), centre, roll,
             (uint8_t)(flat_tiles + RAMP_TILES), h, side, third);
    p->enter_x = (int16_t)arrive;
    if (rotating) {
        p->phase = random_word();
        p->rate = (int16_t)(200 + random_word() % 240u);
        if (random_word() & 1u)
            p->rate = (int16_t)-p->rate;
    }
    /* Spikes (full pads): after the ball has had time to land and get across to
     * its lane, so it is already clear of the lanes they patrol */
    if (!third) {
        int32_t cross = iabs(lane - arrive) * LAT_DEN / LAT_NUM * 7 / 5;
        int32_t first = (land + cross) / FP_SCALE + 8;
        int32_t n = 0;
        while (n < 2 && first + 14 * n <= flat_px - 14)
            ++n;
        p->nspikes = (uint8_t)n;
        p->spike0 = (uint8_t)(first > 250 ? 250 : first);
    }
    /* A canopy over the part of a third-size pad past where the ball lands */
    if (third && !rotating && (random_word() & 1u)) {
        int32_t t0 = land / PX32(TILE_LEN) + 2;
        if (t0 + 2 <= flat_tiles) {
            p->tun0 = (uint8_t)t0;
            p->tun1 = flat_tiles;
        }
    }
    /* The previous pad's air coins follow the arc across the gap, to where the
     * ball is expected to arrive */
    prev->gap = (uint8_t)gap;
    prev->arc_to = (int16_t)arrive;
    arc_samples(speed, prev->ramp_h, gap, prev->arc_h);
    ++npads;
}

/* A coin's place in its pad's frame: sideways along the surface, up from it, and ahead of the front edge */
static Vector3 coin_local(const Pad *p, uint8_t k) {
    if (k < 3) {
        /* The coins lead from where the ball arrives to the ramp lane; the
         * first and last are pushed toward a side lane, the risky ones */
        int32_t x = p->enter_x + (lane_x(p) - p->enter_x) * (k + 1) / 4;
        if (!p->third && k != 1) {
            int32_t o = (int32_t)((p->seed >> (4 * k)) % 3u) - 1;
            x += o * PX32(LANE_OFF) / 2;
        }
        int32_t lim = pad_hw(p) - PX32(4);
        x = x > p->x + lim ? p->x + lim : x < p->x - lim ? p->x - lim : x;
        return (Vector3){(int16_t)(x - p->x), (int16_t)-PX32(4), (int16_t)(pad_flat(p) * (k + 1) / 4)};
    }
    /* In the air past the far end, on the arc the ball takes */
    uint8_t a = (uint8_t)(k - 3);
    int32_t x = lane_x(p) + (p->arc_to - lane_x(p)) * (a + 1) / (ARC_COINS + 1);
    return (Vector3){(int16_t)(x - p->x), (int16_t)-p->arc_h[a],
                     (int16_t)(pad_len(p) + PX32(p->gap) * (a + 1) / (ARC_COINS + 1))};
}

/* A child of the pad's anchor: it follows the anchor's position and roll, so it
 * stays on the surface however the pad turns */
static ObjectRef spawn_child(const Pad *p, ObjectState state, int kind, int16_t radius, Vector3 local,
                             angle_t tag) {
    PhysicsObject o = {
        .object = {.state = state,
                   .kind = kind,
                   .collider = {.type = SPHERE, .shape.sphere = {radius}}},
        .body = {.position = {(int16_t)(p->x + local.x), (int16_t)(p->y + local.y), (int16_t)(p->z + local.z)},
                 .parented = {.parent = p->anchor, .local_offset = local, .local_roll = tag}}};
    return physics_spawn_object(&o).ref;
}

static bool spawn_coin(const Pad *p, uint8_t k) {
    for (uint8_t i = 0; i < COURSE_COINS; ++i) {
        if (physics_get_object_by_ref(coins[i]))
            continue;
        coins[i] = spawn_child(p, GHOST, PICKUP, k < 3 ? PX_TO_FP(BALL_R) : PX_TO_FP(AIR_COIN_R),
                               coin_local(p, k), 0);
        return object_ref_is_valid(coins[i]);
    }
    return true; /* all coin models in use: skip this one */
}

/* Where a block is in its pad's frame. The kind decides what moves: a slider
 * swings across its lane, a bobber rises out of the surface and sinks back into
 * it (sunk, it is 7 px from the ball and harmless), a static one doesn't move. */
static Vector3 block_local(const Spike *s, int16_t z) {
    int32_t sn = fp_sin(s->phase);
    int32_t x = s->off, y = -PX32(BALL_R);
    if (s->kind == BLOCK_SLIDE)
        x += mul_q14(PX32(OBST_AMP), sn);
    else if (s->kind == BLOCK_BOB)
        y = -PX32(1) + mul_q14(PX32(5), sn); /* -6 px (standing 9 px out) down to +4 px (sunk) */
    return (Vector3){(int16_t)x, (int16_t)y, z};
}

/* Planned blocks, each in one of the two lanes the ramp isn't in */
static bool spawn_blocks(const Pad *p) {
    if (p->third || !p->nspikes)
        return true;
    int8_t others[2] = {(int8_t)(p->lane == -1 ? 0 : -1), (int8_t)(p->lane == 1 ? 0 : 1)};
    for (uint8_t k = 0; k < p->nspikes; ++k) {
        uint8_t slot = 0;
        while (slot < OBST_MAX && physics_get_object_by_ref(spikes[slot].ref))
            ++slot;
        if (slot == OBST_MAX)
            return true;
        Spike *s = &spikes[slot];
        int8_t lane = others[(p->seed >> (3 + k)) & 1u];
        uint16_t pick = (uint16_t)(p->seed * (k + 7u) * 2654u) >> 4;
        s->kind = pick % 100u < 40u ? BLOCK_SLIDE : pick % 100u < 75u ? BLOCK_BOB : BLOCK_STATIC;
        s->off = (int16_t)(lane * PX32(LANE_OFF));
        s->phase = (uint16_t)(p->seed * (k + 3u) * 977u);
        s->rate = s->kind == BLOCK_STATIC ? 0 : (int16_t)(400 + (p->seed >> 5) % 400u);
        if ((p->seed >> (6 + k)) & 1u)
            s->rate = (int16_t)-s->rate;
        s->ref = spawn_child(p, GHOST, BARRIER, PX_TO_FP(OBST_R),
                             block_local(s, (int16_t)PX32(p->spike0 + 14 * k)), s->kind);
        if (!object_ref_is_valid(s->ref))
            return false;
    }
    return true;
}

/* The anchor, and what is parented to it: coins, air coins, blocks */
static bool spawn_group(Pad *p) {
    PhysicsObject a = {
        .object = {.state = GHOST,
                   .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(1)}}},
        .body = {.position = {p->x, p->y, p->z}, .velocity = {0, (int16_t)-rise, 0}, .roll = p->roll}};
    p->anchor = physics_spawn_object(&a).ref;
    if (!object_ref_is_valid(p->anchor))
        return false;
    p->coins_out = true;
    for (uint8_t k = 0; k < 3 + ARC_COINS; ++k)
        if (!spawn_coin(p, k))
            return false;
    return spawn_blocks(p);
}

/* Keep pads planned ahead, put out coins and blocks for the near ones, retire the ones passed */
static bool service_course(void) {
    /* A pad stays until the air coins past its far end are behind too */
    while (npads && pads[0].z + pad_len(&pads[0]) + PX32(pads[0].gap) < PX32(GONE_BEHIND)) {
        physics_despawn_object(pads[0].anchor); /* its children go with it */
        for (uint8_t i = 1; i < npads; ++i)
            pads[i - 1] = pads[i];
        --npads;
    }
    while (npads < PAD_MAX && npads &&
           pads[npads - 1].z + pad_len(&pads[npads - 1]) < PX32(SPAWN_AHEAD))
        add_pad();
    for (uint8_t i = 0; i + 1 < npads; ++i) { /* the last has no next pad yet, so no arc */
        Pad *p = &pads[i];
        if (!p->coins_out && p->z < PX32(COIN_AHEAD) && !spawn_group(p))
            return false;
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
    last_ramp_frac = -1;
    boost_ticks = 0;
    fallbacks = 0;
    next_id = 0;
    for (uint8_t i = 0; i < COURSE_COINS; ++i)
        coins[i] = INVALID_OBJECT_REF;
    for (uint8_t i = 0; i < OBST_MAX; ++i)
        spikes[i].ref = INVALID_OBJECT_REF;

    /* Long flat start with a full-width middle lane: time to get a feel for it */
    npads = 1;
    init_pad(&pads[0], -PX32(40), 0, 0, 12, ramp_height(LEVEL_BASE_SPEED), 0, false);
    pads[0].seed = 0; /* no spikes */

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

    /* Pad data follows the scrolling objects through this tick's move, and
     * the rotating ones turn */
    for (uint8_t i = 0; i < npads; ++i) {
        Pad *p = &pads[i];
        p->z = (int16_t)(p->z - speed);
        p->y = (int16_t)(p->y - rise);
        if (p->rate) {
            /* Swings, and levels out over the ROT_FADE px before its ramp so
             * that it is flat at takeoff */
            p->phase = (uint16_t)(p->phase + (uint16_t)p->rate);
            int32_t to_ramp = p->z + pad_flat(p) - PX32(12);
            int32_t fade = to_ramp <= 0 ? 0 : to_ramp >= PX32(ROT_FADE) ? 16384 : to_ramp * 16384 / PX32(ROT_FADE);
            set_roll(p, (angle_t)(int16_t)mul_q14(mul_q14(ROT_AMP, fp_sin(p->phase)), fade));
        }
    }
    /* Anchors take the same moves: they rise with the hill and turn with the
     * pad, and everything parented to them follows */
    for (uint8_t i = 0; i < npads; ++i) {
        const PhysicsObject *a = physics_get_object_by_ref(pads[i].anchor);
        if (a)
            physics_apply_object_input(pads[i].anchor, (Vector3){0, (int16_t)-rise, 0},
                                       (angle_t)(pads[i].roll - a->body.roll));
    }
    /* Blocks slide across their lane. Moving one is moving its offset from the anchor. */
    for (uint8_t i = 0; i < OBST_MAX; ++i) {
        Spike *s = &spikes[i];
        const PhysicsObject *o = physics_get_object_by_ref(s->ref);
        if (!o)
            continue;
        if (o->body.position.z < PX32(COIN_BEHIND)) {
            physics_despawn_object(s->ref);
            s->ref = INVALID_OBJECT_REF;
            continue;
        }
        if (s->kind == BLOCK_STATIC)
            continue;
        s->phase = (uint16_t)(s->phase + (uint16_t)s->rate);
        PhysicsObject *m = physics_get_object_by_ref_mut(s->ref);
        Vector3 at = block_local(s, m->body.parented.local_offset.z);
        m->body.parented.local_offset.x = at.x;
        m->body.parented.local_offset.y = at.y;
    }
    /* Retire coins that were missed */
    for (uint8_t i = 0; i < COURSE_COINS; ++i) {
        const PhysicsObject *c = physics_get_object_by_ref(coins[i]);
        if (c && c->body.position.z < PX32(COIN_BEHIND)) {
            physics_despawn_object(coins[i]);
            coins[i] = INVALID_OBJECT_REF;
        }
    }
    if (boost_ticks)
        --boost_ticks;

    /* The ball stays at z = 0. A tilted pad slides it to the low side. */
    Vector3 v = ball->body.velocity;
    int32_t bx = ball->body.position.x;
    int32_t by = ball->body.position.y;
    /* Stick to sideways speed, scaled with the game's speed */
    int32_t push = (int32_t)steering * speed / 32;
    const Pad *under = NULL;
    for (uint8_t i = 0; i < npads && !under; ++i)
        if (over_pad(&pads[i], bx, 0))
            under = &pads[i];
    if (under && carried)
        push += mul_q14(under->tan, DRIFT_K) * speed / LEVEL_BASE_SPEED;
    v.x = (int16_t)push;
    v.z = (int16_t)-ball->body.position.z;
    bx += push;
    bool held = false;
    int32_t ramp_frac = -1;
    for (uint8_t i = 0; i < npads; ++i) {
        int32_t target;
        if (!support_target(&pads[i], bx, 0, &target, &ramp_frac))
            continue;
        /* Take the surface's motion as the ball's own velocity while it is
         * held (the ball must not keep the velocity that put it there), and
         * catch it if the move would otherwise leave it under the surface. A
         * ball that comes down onto a pad is not held until it touches. */
        if (carried) {
            /* Where it is now against where the surface is now. Not its
             * velocity: that is whatever lifted it here. */
            int32_t below = by - target;
            held = below >= -SNAP_MAX && below <= SNAP_MAX;
        } else {
            int32_t above = target - (by + v.y + GRAVITY); /* > 0: stays above it */
            held = above < 0 && above >= -SNAP_MAX;
        }
        if (held)
            v.y = (int16_t)(target - by - GRAVITY);
        break;
    }
    /* Coming off the top of a wedge, the ramp throws it */
    if (carried && !held && last_ramp_frac >= 12000) {
        v.y = (int16_t)(v.y * BOOST_NUM / BOOST_DEN);
        boost_ticks = 30;
    }
    last_ramp_frac = held ? ramp_frac : -1;
    carried = held;
    physics_apply_player_input(player, v);
    return true;
}

bool demo_crashed(PlayerRef player) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball)
        return false;
    int32_t bx = ball->body.position.x, by = ball->body.position.y;
    /* The walls of a tunnel kill: more than the ball's radius off the centre line, in the mouth or inside */
    for (uint8_t i = 0; i < npads; ++i) {
        const Pad *p = &pads[i];
        int32_t t = -p->z;
        if (p->tun0 != p->tun1 && t >= PX32(p->tun0 * TILE_LEN) && t <= PX32(p->tun1 * TILE_LEN) &&
            iabs(bx - p->x) > pad_hw(p) - PX32(BALL_R) + PX32(1) / 2)
            return true;
    }
    for (uint8_t i = 0; i < npads; ++i) {
        int32_t target;
        if (!support_target(&pads[i], bx, 0, &target, NULL))
            continue;
        /* Inside the slab or the side of a ramp: it was not caught from above */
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
        o->front_z = p->z;
        /* The slab hangs from the top surface, perpendicular to it */
        int32_t s = fp_sin(p->roll), c = fp_cos(p->roll), hh = PX32(SLAB_HALF_H);
        o->center = (Vector3){(int16_t)(p->x - mul_q14(hh, s)), (int16_t)(p->y + mul_q14(hh, c)),
                              (int16_t)((z0 + z1) / 2)};
        o->half_w = (fp6_t)pad_hw(p);
        o->half_h = PX_TO_FP(SLAB_HALF_H);
        o->half_d = (fp6_t)((z1 - z0) / 2);
        o->roll = p->roll;
        int32_t zr = p->z + pad_flat(p);
        int32_t rx = lane_x(p);
        o->ramp = zr >= z_clip;
        o->ramp_base = (Vector3){(int16_t)rx, (int16_t)surface_y(p, rx),
                                 (int16_t)(zr + PX32(RAMP_LEN) / 2)};
        o->ramp_h = (fp6_t)PX32(p->ramp_h);
        o->ramp_half_w = PX_TO_FP(RAMP_HW);
        o->ramp_half_d = (fp6_t)(PX32(RAMP_LEN) / 2);
        o->tunnel = false;
        if (p->tun0 != p->tun1) {
            int32_t t0 = p->z + PX32(p->tun0 * TILE_LEN), t1 = p->z + PX32(p->tun1 * TILE_LEN);
            if (t0 < PX32(TUNNEL_CLIP))
                t0 = PX32(TUNNEL_CLIP);
            if (t1 > t0 + PX32(4)) {
                o->tunnel = true;
                o->tunnel_base = (Vector3){p->x, p->y, (int16_t)((t0 + t1) / 2)};
                o->tunnel_h = PX_TO_FP(TUNNEL_H);
                o->tunnel_half_d = (fp6_t)((t1 - t0) / 2);
            }
        }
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

bool demo_course_in_tunnel(void) {
    for (uint8_t i = 0; i < npads; ++i) {
        const Pad *p = &pads[i];
        int32_t t = -p->z;
        if (p->tun0 != p->tun1 && t >= PX32(p->tun0 * TILE_LEN) && t <= PX32(p->tun1 * TILE_LEN))
            return true;
    }
    return false;
}

/* Ticks left of the glow after a ramp's boost */
uint8_t demo_course_boost(void) { return boost_ticks; }
