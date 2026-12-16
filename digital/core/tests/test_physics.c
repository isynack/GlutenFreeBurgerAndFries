#include "physics.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

static const Object collectable_obj = {
    .state = GHOST,
    .collider = {.type = DIAMOND,
                 .shape.diamond = {.half_w = PX_TO_FP(5),
                                   .half_h = PX_TO_FP(5),
                                   .half_d = PX_TO_FP(5)}},
};

static const Object player_obj = {
    .state = ACTIVE,
    .collider = {.type = SPHERE, .shape.sphere = {.radius = PX_TO_FP(5)}},
};

static const Object floor_box_obj = {
    .state = STATIC,
    .collider = {.type = RECTANGLE,
                 .shape.rectangle = {.half_w = PX_TO_FP(50),
                                     .half_h = PX_TO_FP(5),
                                     .half_d = PX_TO_FP(50)}},
};

// static const Object ramp_obj = {
//     .state = STATIC,
//     .collider = {.type = RAMP,
//                  .shape.ramp = {.half_w = PX_TO_FP(20),
//                                 .height = PX_TO_FP(20),
//                                 .length = PX_TO_FP(20)}},
// };

static void test_spawn_and_generations(void) {
    printf("Testing spawn, despawn, and generational handles...\n");
    physics_init();

    PhysicsObject player_template = {
        .object = player_obj,
        .body = {.position = {0, 0, 0}},
    };
    PlayerSpawnResult p_res = physics_spawn_player(&player_template);
    assert(p_res.err == SPAWN_OK);
    assert(physics_get_num_players() == 1);

    PhysicsObject collectable = {
        .object = collectable_obj,
        .body = {.position = {PX_TO_FP(10), PX_TO_FP(10), PX_TO_FP(10)}},
    };
    ObjectRef refs[MAX_OBJECTS];
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        ObjectSpawnResult res = physics_spawn_object(&collectable);
        assert(res.err == SPAWN_OK);
        refs[i] = res.ref;
    }
    assert(physics_get_num_objects() == MAX_OBJECTS);

    // Full world check
    ObjectSpawnResult full_res = physics_spawn_object(&collectable);
    assert(full_res.err == SPAWN_ERR_FULL);
    assert(!physics_despawn_object(full_res.ref));

    // Despawn all and verify stale handle rejection
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        assert(physics_despawn_object(refs[i]));
    }
    assert(physics_get_num_objects() == 0);
    assert(!physics_despawn_object(refs[0]));
    assert(physics_get_object_by_ref(refs[0]) == NULL);

    // Respawning in slot 0 must bump generation so old refs[0] stays invalid
    ObjectSpawnResult respawn = physics_spawn_object(&collectable);
    assert(respawn.err == SPAWN_OK);
    assert(respawn.ref.index == refs[0].index);
    assert(respawn.ref.generation != refs[0].generation);
    assert(physics_get_object_by_ref(refs[0]) == NULL);
    assert(physics_get_object_by_ref(respawn.ref) != NULL);
}

static void test_integration_movement_and_scroll(void) {
    printf(
        "Testing velocity integration, gravity, drag, roll, and scroll...\n");
    physics_init();
    physics_set_scroll_speed(PX_TO_FP(4));

    PhysicsObject p = {
        .object = player_obj,
        .body = {.position = {0, 0, 0},
                 .velocity = {PX_TO_FP(16), 0, 0},
                 .roll = 0,
                 .omega = DEG_TO_ANGLE(10),
                 .gravity_enabled = true,
                 .drag_enabled = true},
    };
    PlayerRef pref = physics_spawn_player(&p).ref;

    PhysicsObject wall = {
        .object = floor_box_obj,
        .body = {.position = {0, 0, PX_TO_FP(100)}},
    };
    ObjectRef wref = physics_spawn_object(&wall).ref;

    tick_physics();

    const PhysicsObject *p_after = physics_get_player_by_ref(pref);
    assert(p_after != NULL);
    // Drag on 16 px/tick removes 16/16 = 1 px/tick -> 15 px/tick
    assert(p_after->body.velocity.x == PX_TO_FP(15));
    assert(p_after->body.position.x == PX_TO_FP(15));
    // Gravity added once
    assert(p_after->body.velocity.y == GRAVITY);
    assert(p_after->body.position.y == GRAVITY);
    // Roll integrated
    assert(p_after->body.roll == DEG_TO_ANGLE(10));

    // STATIC obstacle scrolled toward player along -Z by world.speed
    const PhysicsObject *w_after = physics_get_object_by_ref(wref);
    assert(w_after != NULL);
    assert(w_after->body.position.z == PX_TO_FP(96));
}

static void test_integration_ghost_vs_solid_collisions(void) {
    printf("Testing GHOST trigger hits vs STATIC solid push-out & velocity "
           "deflection...\n");
    physics_init();

    // Player at origin moving down (+Y) at 4 px/tick and right (+X) at 3
    // px/tick
    PhysicsObject p = {
        .object = player_obj,
        .body = {.position = {0, 0, 0},
                 .velocity = {PX_TO_FP(3), PX_TO_FP(4), 0},
                 .gravity_enabled = false,
                 .drag_enabled = false},
    };
    PlayerRef pref = physics_spawn_player(&p).ref;

    // 1. Overlapping GHOST coin right in front of player (at X=3, Y=4)
    PhysicsObject coin = {
        .object = collectable_obj,
        .body = {.position = {PX_TO_FP(3), PX_TO_FP(4), 0}},
    };
    ObjectRef coin_ref = physics_spawn_object(&coin).ref;

    // 2. Floor box whose top surface sits at Y = 7 (half_h = 5 -> center at Y =
    // 12) After moving to Y = 4, player sphere (radius = 5) reaches Y = 9 -> 2
    // px overlap!
    PhysicsObject floor_obj = {
        .object = floor_box_obj,
        .body = {.position = {0, PX_TO_FP(12), 0}},
    };
    ObjectRef floor_ref = physics_spawn_object(&floor_obj).ref;

    tick_physics();

    // Both coin and floor should register as hits, and inactive slots must NOT
    uint8_t hit_count = 0;
    const ObjectRef *hits = physics_get_player_hits(pref, &hit_count);
    assert(hits != NULL);
    assert(hit_count == 2);
    assert(physics_is_player_hitting(pref, coin_ref));
    assert(physics_is_player_hitting(pref, floor_ref));

    // GHOST coin must NOT push player back, while floor pushes player up to Y =
    // 2
    const PhysicsObject *p_after = physics_get_player_by_ref(pref);
    assert(p_after->body.position.x == PX_TO_FP(3));
    assert(p_after->body.position.y == PX_TO_FP(2));

    // Velocity deflection via vec3_project: vertical fall (4) cancelled, X
    // slide (3) preserved
    assert(p_after->body.velocity.x == PX_TO_FP(3));
    assert(p_after->body.velocity.y == 0);
}

static void test_integration_rolled_obstacle_and_parenting(void) {
    printf(
        "Testing rolled obstacle collision and parent-child attachment...\n");
    physics_init();

    // Rectangular bar (half_w = 20, half_h = 2) rotated 90 degrees -> tall
    // vertical wall (w=4, h=40)
    PhysicsObject bar = {
        .object = {.state = STATIC,
                   .collider = {.type = RECTANGLE,
                                .shape.rectangle = {.half_w = PX_TO_FP(20),
                                                    .half_h = PX_TO_FP(2),
                                                    .half_d = PX_TO_FP(10)}}},
        .body = {.position = {0, 0, 0}, .roll = DEG_TO_ANGLE(90)},
    };
    ObjectRef bar_ref = physics_spawn_object(&bar).ref;

    // Attach a child hazard at local offset (10, 0, 0); rotated 90 deg -> world
    // (0, 10, 0)
    PhysicsObject child = {
        .object = collectable_obj,
        .body = {.parented = {.parent = bar_ref,
                              .local_offset = {PX_TO_FP(10), 0, 0}}},
    };
    ObjectRef child_ref = physics_spawn_object(&child).ref;

    // Player at (0, -15, 0): misses an unrotated bar (half_h=2), hits the
    // 90-deg rolled bar (half_h=20)
    PhysicsObject p = {
        .object = player_obj,
        .body = {.position = {0, PX_TO_FP(-15), 0}},
    };
    PlayerRef pref = physics_spawn_player(&p).ref;

    tick_physics();

    assert(physics_is_player_hitting(pref, bar_ref));

    const PhysicsObject *child_after = physics_get_object_by_ref(child_ref);
    assert(child_after != NULL);
    assert(child_after->body.position.x == 0);
    assert(child_after->body.position.y == PX_TO_FP(10));

    // Despawning parent must automatically despawn child on next tick
    assert(physics_despawn_object(bar_ref));
    tick_physics();
    assert(physics_get_object_by_ref(child_ref) == NULL);
}

int main(void) {
    test_spawn_and_generations();
    test_integration_movement_and_scroll();
    test_integration_ghost_vs_solid_collisions();
    test_integration_rolled_obstacle_and_parenting();

    printf("\nAll physics integration tests passed!\n");
    return 0;
}
