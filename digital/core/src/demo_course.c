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

static bool spawn_row(void) {
    int previous = coin_lane;
    if (coin_lane == 1)
        coin_lane = (int)(random_word() % 3u);
    else if (random_word() & 1u)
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
    int end = lead + (coins - 1) * spacing;
    if (!spawn_target(0, false, (first - 1) * 14, end))
        return false;
    if (barriers == 2 &&
        !spawn_target(1, false, (2 - coin_lane - first) * 14, end))
        return false;

    int x = (previous - 1) * 14;
    for (int i = 0; i < coins; ++i) {
        x = next_x(x, i == 0 ? 10 : 4, (coin_lane - 1) * 14, coins - i - 1);
        if (!spawn_target(barriers + (unsigned)i, true, x, lead + i * spacing))
            return false;
    }
    return true;
}

bool demo_start(PlayerRef *player) {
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
    runway = physics_spawn_object(&track).ref;
    return player_ref_is_valid(*player) && object_ref_is_valid(runway);
}

bool demo_prepare(PlayerRef player, int16_t steering) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball)
        return false;
    Vector3 v = ball->body.velocity;
    v.x = steering;
    physics_apply_player_input(player, v);
    /* Cancel scrolling only for the test floor. */
    if (!physics_apply_object_input(
            runway, (Vector3){0, 0, physics_get_scroll_speed()}, 0))
        return false;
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
    return spawn_row();
}
