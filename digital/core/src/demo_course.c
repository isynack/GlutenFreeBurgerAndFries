#include "demo_course.h"
#ifdef __XC16__
#include <xc.h>
#else
#include <time.h>
#endif

#define COURSE_MAX_COINS 6
#define COURSE_MAX_BARRIERS 2

/* One row has three lanes. Its first object is always a barrier, so
 * collecting the coin cannot cause the rest of the row to disappear. */
#define ROW_SIZE (COURSE_MAX_BARRIERS + COURSE_MAX_COINS)
static ObjectRef runway, row[ROW_SIZE];
static uint16_t rng;
static int coin_lane;
static bool use_terrain, grounded, opening_row;
static uint16_t terrain_phase, previous_phase;
static fp6_t previous_x, previous_y;

uint16_t demo_terrain_phase(void) { return terrain_phase; }

static uint16_t random_word(void) {
    rng ^= (uint16_t)(rng << 7);
    rng ^= (uint16_t)(rng >> 9);
    rng ^= (uint16_t)(rng << 8);
    return rng;
}

static bool spawn_target(unsigned index, bool coin, int x, int z) {
    PhysicsObject target = {
        .object = {.state = GHOST,
                   .kind = coin ? PICKUP : BARRIER,
                   .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}}},
        .body = {.position = {PX_TO_FP(x), 0, PX_TO_FP(z)}}};
    row[index] = physics_spawn_object(&target).ref;
    return object_ref_is_valid(row[index]);
}

/* Pick a random bend that is reachable from the previous coin and still
 * leaves enough steps to meet the opening in the barrier row. */
static int next_x(int x, int step, int goal, int remaining) {
    int left = x - step, right = x + step;
    if (left < -18)
        left = -18;
    if (right > 18)
        right = 18;
    if (left < goal - remaining * 4)
        left = goal - remaining * 4;
    if (right > goal + remaining * 4)
        right = goal + remaining * 4;
    return left + (int)(random_word() % (unsigned)(right - left + 1));
}

/* Generate the landing trail on approach, while the player can still
 * see across the gap. Keep the middle clear for the upcoming side cut. */
static bool spawn_landing(int local) {
    int speed = physics_get_scroll_speed();
    int first = 244 + 20 * (speed - LEVEL_BASE_SPEED) / FP_SCALE;
    int spacing = (12 * speed + FP_SCALE - 1) / FP_SCALE;
    if (spacing < 16)
        spacing = 16;
    int count = 1 + (320 - first) / spacing;
    if (count < 2)
        count = 2;
    int lead = first - local / FP_SCALE;
    int end = lead + (count - 1) * spacing;
    int side = (random_word() & 1u) ? 14 : -14;
    if (!spawn_target(0, false, side, end))
        return false;
    if ((random_word() & 1u) && !spawn_target(1, false, -side, end))
        return false;
    for (int i = 0; i < count; ++i) {
        int x = i == 0 || i == count - 1 ? 0 : (int)(random_word() % 5u) - 2;
        if (!spawn_target(2u + (unsigned)i, true, x, lead + i * spacing))
            return false;
    }
    return true;
}

static bool spawn_row(void) {
    int previous = coin_lane;
    if (coin_lane == 1)
        coin_lane = (int)(random_word() % 3u);
    else if (random_word() & 1u)
        coin_lane = 1;
    if (use_terrain && opening_row)
        coin_lane = 1;
    int first = (coin_lane + 1 + (int)(random_word() & 1u)) % 3;
    unsigned barriers = 1u + (random_word() & 1u);
    int coins = 4 + (int)(random_word() % (COURSE_MAX_COINS - 3u));
    int lead = 68 + (int)(random_word() % 13u);
    /* At least twelve ticks between coins at the current scroll speed.
     * Allow for the calibrated joystick deadband. */
    int spacing = (12 * physics_get_scroll_speed() + FP_SCALE - 1) / FP_SCALE;
    if (spacing < 16)
        spacing = 16;
    if (use_terrain && opening_row) {
        coins = 4;
        lead = 68;
    }
    int end = lead + (coins - 1) * spacing;
    if (use_terrain && opening_row && end >= 144)
        return true; /* A test run starting at high speed skips the tutorial. */
    if (!spawn_target(0, false, (first - 1) * 14, end))
        return false;
    if (barriers == 2 &&
        !spawn_target(1, false, (2 - coin_lane - first) * 14, end))
        return false;

    /* Approach the alternating cut down the middle. Start the next
     * trail at center, then bend toward the random opening as usual. */
    int x = use_terrain ? 0 : (previous - 1) * 14;
    for (int i = 0; i < coins; ++i) {
        if (!use_terrain || !opening_row) {
            int step = i == 0 ? 10 : 4;
            if (use_terrain && i == 0)
                step = 2; /* Four coins can still reach either outer lane. */
            x = next_x(x, step, (coin_lane - 1) * 14, coins - i - 1);
        }
        if (!spawn_target(barriers + (unsigned)i, true, x, lead + i * spacing))
            return false;
    }
    return true;
}

static bool start_course(PlayerRef *player, bool terrain) {
    use_terrain = terrain;
    grounded = opening_row = true;
    terrain_phase = previous_phase = 0;
    previous_y = 0;
    physics_init();
    /* Keep the stream moving across restarts even within one second. */
#ifdef __XC16__
    rng ^= TMR1;
#else
    rng ^= (uint16_t)time(NULL);
#endif
    if (!rng)
        rng = 0xace1u;
    random_word();
    coin_lane = 1;
    for (unsigned i = 0; i < ROW_SIZE; ++i)
        row[i] = INVALID_OBJECT_REF;
    PhysicsObject ball = {
        .object = {.state = ACTIVE,
                   .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}}},
        .body = {.gravity_enabled = true}};
    PhysicsObject track = {
        .object = {.state = ACTIVE,
                   .collider = {.type = RECTANGLE,
                                .shape.rectangle = {PX_TO_FP(24), PX_TO_FP(3),
                                                    PX_TO_FP(40)}}},
        .body = {.position = {0, PX_TO_FP(6), 0}}};
    *player = physics_spawn_player(&ball).ref;
    runway = terrain ? INVALID_OBJECT_REF : physics_spawn_object(&track).ref;
    return player_ref_is_valid(*player) && (terrain || object_ref_is_valid(runway));
}

bool demo_start(PlayerRef *player) { return start_course(player, false); }

bool demo_start_terrain(PlayerRef *player) {
    return start_course(player, true);
}

bool demo_prepare(PlayerRef player, int16_t steering) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball)
        return false;
    Vector3 v = ball->body.velocity;
    v.x = steering;
    physics_apply_player_input(player, v);
    if (use_terrain) {
        previous_phase = terrain_phase;
        previous_x = ball->body.position.x;
        previous_y = ball->body.position.y;
        terrain_phase = (uint16_t)(terrain_phase + (uint16_t)physics_get_scroll_speed());
    } else if (!physics_apply_object_input(
                   runway, (Vector3){0, 0, physics_get_scroll_speed()}, 0)) {
        return false;
    }
    /* Retire missed coins before they travel behind the camera. */
    for (unsigned i = 1; i < ROW_SIZE; ++i) {
        const PhysicsObject *o = physics_get_object_by_ref(row[i]);
        if (o && o->object.kind == PICKUP &&
            o->body.position.z < -PX_TO_FP(10)) {
            physics_despawn_object(row[i]);
            row[i] = INVALID_OBJECT_REF;
        }
    }
    const PhysicsObject *old = physics_get_object_by_ref(row[0]);
    if (old && old->body.position.z > -PX_TO_FP(10))
        return true;
    for (unsigned i = 0; i < ROW_SIZE; ++i) {
        if (physics_get_object_by_ref(row[i]))
            physics_despawn_object(row[i]);
        row[i] = INVALID_OBJECT_REF;
    }
    if (use_terrain && (previous_phase & 0x7fffu) < TERRAIN_RAMP_START &&
        (terrain_phase & 0x7fffu) >= TERRAIN_RAMP_START)
        return spawn_landing((int)(previous_phase & 0x7fffu));
    /* Spawn once as we cross 335 px. With a lead of 68..80 and
     * at most 5 intervals of 36, every target lies in [400,595),
     * on flat ground after the cut and before the next ramp at 672. */
    if (use_terrain && !opening_row &&
        !((previous_phase & 0x7fffu) < PX_TO_FP(335) &&
          (terrain_phase & 0x7fffu) >= PX_TO_FP(335)))
        return true;
    bool ok = spawn_row();
    opening_row = false;
    return ok;
}

bool demo_finish(PlayerRef player) {
    if (!use_terrain) return true;
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball) return false;

    TerrainSlice old = terrain_slice(previous_phase, ball->body.position.z);
    TerrainSlice next = terrain_slice(terrain_phase, ball->body.position.z);
    fp6_t x = ball->body.position.x;
    /* The outer lanes are flat. A lateral move onto the raised side of
     * the ramp cannot lift the player through its vertical wall. */
    if (old.kind == COURSE_RAMP &&
        (previous_x < -TERRAIN_RAMP_HALF || previous_x > TERRAIN_RAMP_HALF))
        old.kind = COURSE_FLAT;
    if (next.kind == COURSE_RAMP &&
        (x < -TERRAIN_RAMP_HALF || x > TERRAIN_RAMP_HALF)) {
        next.kind = COURSE_FLAT;
        next.rise = 0;
    }
    fp6_t floor_y = (fp6_t)-next.rise;

    /* A grounded ball automatically launches off the ramp's lip. The
     * minimum upward impulse gives enough airtime even at base speed.
     * Reduce the boost as speed increases to keep landing near the gap. */
    if (grounded && old.kind == COURSE_RAMP && next.kind == COURSE_GAP &&
        x >= -TERRAIN_RAMP_HALF && x <= TERRAIN_RAMP_HALF) {
        int16_t speed = physics_get_scroll_speed();
        fp6_t launch = (fp6_t)-(50 - (speed - LEVEL_BASE_SPEED) / 4);
        grounded = false;
        return physics_set_player_vertical(player, -TERRAIN_RAMP_RISE, launch);
    }

    if (terrain_supports(next, x)) {
        bool landing = ball->body.velocity.y >= 0 &&
                       previous_y <= floor_y &&
                       ball->body.position.y >= floor_y;
        bool follow = grounded && old.kind != COURSE_GAP &&
                      (next.kind != COURSE_RAMP || old.kind == COURSE_RAMP ||
                       (previous_phase & 0x7fffu) < TERRAIN_RAMP_START) &&
                      ball->body.position.y >= floor_y &&
                      terrain_supports(old, x);
        if (landing || follow) {
            grounded = true;
            return physics_set_player_vertical(player, floor_y, 0);
        }
    }
    grounded = false;
    return true;
}
