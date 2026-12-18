#include "demo_course.h"

/* One row has three lanes. Its first object is always a barrier, so
 * collecting the coin cannot cause the rest of the row to disappear. */
static ObjectRef runway, row[COURSE_MAX_BARRIERS + 1];
static uint16_t rng;
static int coin_lane;

static uint16_t random_word(void) {
    rng ^= (uint16_t)(rng << 7);
    rng ^= (uint16_t)(rng >> 9);
    rng ^= (uint16_t)(rng << 8);
    return rng;
}

static bool spawn_row(void) {
    /* Start in the middle, then move at most one lane per row. At top
     * speed the player still has time to reach the next coin. */
    if (coin_lane == -1) coin_lane = 1;
    else if (coin_lane == 1) coin_lane = (int)(random_word() % 3u);
    else if (random_word() & 1u) coin_lane = 1;

    int first = (coin_lane + 1 + (int)(random_word() & 1u)) % 3;
    int lanes[] = {first, coin_lane, 3 - coin_lane - first};
    unsigned count = 2u + (random_word() & 1u);
    int16_t lead = (int16_t)(PX_TO_FP(100) + (random_word() % 21u) * FP_SCALE);
    /* Give fast rows at least 48 ticks of approach time. */
    int16_t minimum = (int16_t)(48 * physics_get_scroll_speed());
    if (lead < minimum) lead = minimum;
    PhysicsObject target = {
        .object = {.state = GHOST, .collider = {.type = SPHERE,
                   .shape.sphere = {PX_TO_FP(3)}}},
        .body = {.position = {0, 0, lead}}
    };
    for (unsigned i = 0; i < count; ++i) {
        target.object.kind = i == 1 ? PICKUP : BARRIER;
        target.body.position.x = (int16_t)((lanes[i] - 1) * PX_TO_FP(14));
        row[i] = physics_spawn_object(&target).ref;
        if (!object_ref_is_valid(row[i])) return false;
    }
    return true;
}

bool demo_start(PlayerRef *player, uint16_t seed) {
    physics_init();
    rng = seed ? seed : 0xace1u;
    coin_lane = -1;
    for (unsigned i = 0; i <= COURSE_MAX_BARRIERS; ++i)
        row[i] = INVALID_OBJECT_REF;
    PhysicsObject ball = {
        .object = {.state = ACTIVE, .collider = {.type = SPHERE,
                    .shape.sphere = {PX_TO_FP(3)}}},
        .body = {.gravity_enabled = true}
    };
    PhysicsObject track = {
        .object = {.state = ACTIVE, .collider = {.type = RECTANGLE,
                    .shape.rectangle = {PX_TO_FP(24), PX_TO_FP(3), PX_TO_FP(40)}}},
        .body = {.position = {0, PX_TO_FP(6), 0}}
    };
    *player = physics_spawn_player(&ball).ref;
    runway = physics_spawn_object(&track).ref;
    return player_ref_is_valid(*player) && object_ref_is_valid(runway);
}

bool demo_prepare(PlayerRef player, int16_t steering) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball) return false;
    Vector3 v = ball->body.velocity;
    v.x = steering;
    physics_apply_player_input(player, v);
    /* Cancel scrolling only for the test floor. */
    if (!physics_apply_object_input(runway, (Vector3){0, 0, physics_get_scroll_speed()}, 0))
        return false;
    const PhysicsObject *old = physics_get_object_by_ref(row[0]);
    if (old && old->body.position.z > -PX_TO_FP(10)) return true;
    for (unsigned i = 0; i <= COURSE_MAX_BARRIERS; ++i) {
        if (physics_get_object_by_ref(row[i])) physics_despawn_object(row[i]);
        row[i] = INVALID_OBJECT_REF;
    }
    return spawn_row();
}
