#include "physics.h"
#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

const Object collectable_obj = {
    .state = GHOST,
    .collider = {.type = DIAMOND, .shape.diamond = {5, 5, 5}},
};

const Object player_obj = {
    .state = ACTIVE,
    .collider = {.type = SPHERE, .shape.sphere = {5}},
};

void test_physics_spawn(void) {

    // test spawning a player
    // test physics init
    PhysicsObject player_object = {
        .object = player_obj,
        .body = {.position = {0, 0, 0},
                 .velocity = {0, 0, 0},
                 .theta = 0,
                 .omega = 0},
    };
    PlayerSpawnResult player_spawn_result =
        physics_spawn_player(&player_object);
    assert(player_spawn_result.err == SPAWN_OK);

    // test spawning an object
    PhysicsObject collectable = {
        .object = collectable_obj,
        .body = {.position = {10, 10, 10},
                 .velocity = {0, 0, 0},
                 .theta = 0,
                 .omega = 0},
    };
    ObjectRef ref[MAX_OBJECTS];
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        ObjectSpawnResult spawn_result = physics_spawn_object(&collectable);
        assert(spawn_result.err == SPAWN_OK);
        ref[i] = spawn_result.ref;
    }
    printf("All spawn tests passed!\n");

    // check that spawning another object fails due to full world
    ObjectSpawnResult object_spawn_result = physics_spawn_object(&collectable);
    assert(object_spawn_result.err == SPAWN_ERR_FULL);
    printf("Spawn full world test passed!\n");

    // test despawning the object
    [[maybe_unused]] bool despawn_result =
        physics_despawn_object(object_spawn_result.ref);
    assert(despawn_result == false); // Should fail because the ref is invalid
    printf("Despawn invalid ref test passed!\n");

    // despawn all objects
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        [[maybe_unused]] bool despawn_result = physics_despawn_object(ref[i]);
        assert(despawn_result == true);
    }
    printf("All despawn tests passed!\n");

    // check if all objects are despawned
    assert(physics_get_num_objects() == 0);
    printf("All objects despawned test passed!\n");

    // check that despawning an already despawned object fails
    [[maybe_unused]] bool despawn_result_invalid =
        physics_despawn_object(ref[0]);
    assert(despawn_result_invalid == false);
    printf("Despawn already despawned object test passed!\n");

    printf("All physics spawn/despawn tests passed!\n");
}

int main(void) {

    // No tests yet, gotta finish the physics engine first. For now, just make
    // sure the header compiles.

    physics_init();

    printf("Physics init test passed!\n");

    test_physics_spawn();

    printf("All physics tests passed!\n");
    return 0;
}
