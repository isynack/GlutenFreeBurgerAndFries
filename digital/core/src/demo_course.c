#include "demo_course.h"

/* The runway stays under the player. Recycle one moving target at a time:
 * three center coins followed by a barrier on the right. */
static ObjectRef runway, target;
static uint8_t sequence;

bool demo_start(PlayerRef *player) {
    physics_init();
    sequence = 0;
    target = INVALID_OBJECT_REF;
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
    const PhysicsObject *old = physics_get_object_by_ref(target);
    if (old && old->body.position.z > PX_TO_FP(-10)) return true;
    if (old) physics_despawn_object(target);

    bool hazard = sequence % 4u == 3u;
    PhysicsObject next = {
        .object = {.state = GHOST, .kind = hazard ? BARRIER : PICKUP,
                   .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}}},
        .body = {.position = {0, 0, PX_TO_FP(100)}}
    };
    if (hazard)
        next.body.position.x = PX_TO_FP(12);
    ++sequence;
    target = physics_spawn_object(&next).ref;
    return object_ref_is_valid(target);
}
