#include "physics.h"
#include <stddef.h>

typedef struct {
    PhysicsObject player;
    PhysicsObject objects[MAX_OBJECTS];
    int16_t speed;
} PhysicsWorld;

static PhysicsWorld world;
// making sure dead references dont hit
static uint8_t generations[MAX_OBJECTS];
// references to objects that the player is currently colliding with
// refreshed every tick
static ObjectRef player_hits[MAX_OBJECTS];
static uint8_t num_player_hits;

SpawnError physics_init(const PhysicsObject *player_object) {
    // reset everything to initial state
    if (player_object == NULL) {
        return SPAWN_ERR_INVALID_TYPE;
    }

    world.player = *player_object;
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        world.objects[i].object.state = INACTIVE;
        generations[i] = 0;
    }

    world.speed = 0;
    num_player_hits = 0;

    return SPAWN_OK;
}

SpawnResult physics_spawn_object(const PhysicsObject *template_obj) {
    if (template_obj == NULL) {
        return (SpawnResult){.ref = INVALID_OBJECT_REF,
                             .err = SPAWN_ERR_INVALID_TYPE};
    }

    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        if (world.objects[i].object.state == INACTIVE) {
            world.objects[i] = *template_obj;
            generations[i]++; // Bump generation on every spawn
            return (SpawnResult){
                .ref = (ObjectRef){.index = i, .generation = generations[i]},
                .err = SPAWN_OK};
        }
    }

    return (SpawnResult){.ref = INVALID_OBJECT_REF, .err = SPAWN_ERR_FULL};
}

bool physics_despawn_object(ObjectRef ref) {
    if (!object_ref_is_valid(ref)) {
        return false; // Invalid index
    }
    if (generations[ref.index] != ref.generation ||
        world.objects[ref.index].object.state == INACTIVE) {
        return false; // Handle is stale; object already despawned
    }

    world.objects[ref.index].object.state = INACTIVE;
    return true;
}

bool physics_despawn_all_objects(void) {
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        world.objects[i].object.state = INACTIVE;
    }
    return true;
}

uint8_t physics_get_num_objects(void) {
    uint8_t count = 0;
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        if (world.objects[i].object.state != INACTIVE) {
            count++;
        }
    }
    return count;
}

void physics_apply_player_input(Vector3 input) {
    world.player.body.velocity = input;
}

bool physics_apply_object_input(ObjectRef ref, Vector3 velocity,
                                int16_t omega) {
    if (!object_ref_is_valid(ref)) {
        return false; // Invalid reference
    }
    if (generations[ref.index] != ref.generation ||
        world.objects[ref.index].object.state == INACTIVE) {
        return false; // Handle is stale; object already despawned
    }

    world.objects[ref.index].body.velocity = velocity;
    world.objects[ref.index].body.omega = omega;
    return true;
}

bool physics_is_player_hitting(ObjectRef ref) {
    if (!object_ref_is_valid(ref)) {
        return false; // Invalid reference
    }
    for (uint8_t i = 0; i < num_player_hits; i++) {
        if (player_hits[i].index == ref.index &&
            player_hits[i].generation == ref.generation) {
            return true;
        }
    }
    return false;
}

const ObjectRef *physics_get_player_hits(uint8_t *out_count) {
    if (out_count != NULL) {
        *out_count = num_player_hits;
    }
    return player_hits;
}

void physics_set_scroll_speed(int16_t speed) { world.speed = speed; }

const PhysicsObject *physics_get_player(void) { return &world.player; }

const PhysicsObject *physics_get_object(uint8_t index) {
    if (index >= MAX_OBJECTS) {
        return NULL; // Invalid index
    }
    if (world.objects[index].object.state == INACTIVE) {
        return NULL; // Object is inactive
    }
    return &world.objects[index];
}

const PhysicsObject *physics_get_object_by_ref(ObjectRef ref) {
    if (ref.index >= MAX_OBJECTS) {
        return NULL; // Invalid index
    }
    if (generations[ref.index] != ref.generation ||
        world.objects[ref.index].object.state == INACTIVE) {
        return NULL; // Handle is stale; object already despawned
    }
    return &world.objects[ref.index];
}

int16_t physics_get_scroll_speed(void) { return world.speed; }

static void integrate_velocities(RigidBody *body) {
    if (body->gravity_enabled) {
        body->velocity.y = (int16_t)(body->velocity.y + GRAVITY);
        if (body->velocity.y > MAX_VELOCITY) {
            body->velocity.y = MAX_VELOCITY;
        }
    }

    // Lateral X drag (linear + proportional)
    if (body->drag_enabled) {
        int16_t drag = (int16_t)(body->velocity.x / 16);
        if (drag == 0 && body->velocity.x != 0) {
            body->velocity.x =
                body->velocity.x + ((body->velocity.x > 0) ? -1 : 1);
        } else {
            body->velocity.x = body->velocity.x - drag;
        }
    }

    // Integrate positions 1 tick
    body->position.x = body->position.x + body->velocity.x;
    body->position.y = body->position.y + body->velocity.y;
    body->position.z = body->position.z + body->velocity.z;

    // Integrate roll angle and wrap within [0, 360) in Q10.6
    body->theta = (int16_t)((body->theta + body->omega) % DEG_TO_FP(360));
    if (body->theta < 0) {
        body->theta = (int16_t)(body->theta + DEG_TO_FP(360));
    }
}

// had to get help here with the 2D rotation math
static void follow_parent(RigidBody *child, const RigidBody *parent) {
    int16_t s = 0;
    int16_t c = 16384; // cos(0) = 1.0 in Q1.14 fixed point

    if (parent->theta != 0) {
        fp_sincos(parent->theta, &s, &c);
    }

    // Rotate (local_offset.x, local_offset.y) by parent->theta around Z axis
    // Use int32_t intermediate so Q10.6 * Q1.14 (Q11.20) never overflows, then
    // >> 14 back to Q10.6
    int16_t rot_x = (int16_t)(((int32_t)child->parented.local_offset.x * c -
                               (int32_t)child->parented.local_offset.y * s) >>
                              14);
    int16_t rot_y = (int16_t)(((int32_t)child->parented.local_offset.x * s +
                               (int32_t)child->parented.local_offset.y * c) >>
                              14);

    // Write final world coordinates into child->position
    child->position.x = (int16_t)(parent->position.x + rot_x);
    child->position.y = (int16_t)(parent->position.y + rot_y);
    child->position.z =
        (int16_t)(parent->position.z + child->parented.local_offset.z);

    // Inherit parent roll so child sprite tilts with the platform
    child->theta = (int16_t)((parent->theta + child->theta + child->omega) %
                             DEG_TO_FP(360));
    if (child->theta < 0) {
        child->theta = (int16_t)(child->theta + DEG_TO_FP(360));
    }
}

void tick_physics_integrate_velocities(void) {
    // integrate player velocity and position
    // Player integration
    integrate_velocities(&world.player.body);

    // Independent objects (integrate velocity + world scroll)
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        PhysicsObject *obj = &world.objects[i];
        if (obj->object.state == INACTIVE) {
            continue;
        }

        if (object_ref_is_valid(obj->body.parented.parent)) {
            // Verify parent still exists, if despawned, delete child
            // immediately
            if (physics_get_object_by_ref(obj->body.parented.parent) == NULL) {
                obj->object.state = INACTIVE;
            }
            continue;
        }

        if (obj->object.state == ACTIVE || obj->object.state == GHOST) {
            integrate_velocities(&obj->body);
        }

        // Apply track scroll along -Z
        obj->body.position.z = (int16_t)(obj->body.position.z - world.speed);
    }

    // Child objects follow their parent's new world position & roll
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        PhysicsObject *obj = &world.objects[i];
        if (obj->object.state == INACTIVE ||
            !object_ref_is_valid(obj->body.parented.parent)) {
            continue;
        }

        const PhysicsObject *parent =
            physics_get_object_by_ref(obj->body.parented.parent);
        if (parent != NULL) {
            follow_parent(&obj->body, &parent->body);
        }
    }
}

// static bool collide_objects(const PhysicsObject *a, const PhysicsObject *b,
//                             bool resolve) {}

// void tick_physics_check_collisions(void) {
//     num_player_hits = 0; // Reset player hits for this tick

//     // Check collisions between player and objects
//     for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
//         PhysicsObject *obj = &world.objects[i];
//         if (obj->object.state == INACTIVE) {
//             continue;
//         }

//         if (collide_objects(&world.player, obj, true)) {
//             if (num_player_hits < MAX_OBJECTS) {
//                 player_hits[num_player_hits++] =
//                     (ObjectRef){.index = i, .generation = generations[i]};
//             }
//         }
//     }
// }

void tick_physics(void) {
    num_player_hits = 0; // Reset player hits for this tick

    // update player position based on velocity and speed
    tick_physics_integrate_velocities();

    // update other objects' positions based on their velocities and speed
    // check collisions between player and objects
    // register hazard hits
}
