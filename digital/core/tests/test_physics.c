#include "physics.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void) {

  // No tests yet, gotta finish the physics engine first. For now, just make
  // sure the header compiles.

  // test physics init
  physics_init();

  // test spawning an object
  PhysicsObject collectable = {
      .object = {.state = GHOST,
                 .collider = {.type = DIAMOND, .shape.diamond = {5, 5, 5}}},
      .body = {.position = {10, 10, 10},
               .velocity = {0, 0, 0},
               .theta = 0,
               .omega = 0},
  };

  SpawnResult spawn_result = physics_spawn_object(&collectable);
  assert(spawn_result.err == SPAWN_OK);

  // test despawning the object
  bool despawn_result = physics_despawn_object(spawn_result.ref);
  assert(despawn_result == true);

  printf("All physics tests passed!\n");
  return 0;
}
