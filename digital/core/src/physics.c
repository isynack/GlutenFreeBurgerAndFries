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
            // If the velocity is greater than zero, decrease, else increase
            // Do nothing if it is already zero
            if (body->velocity.x > 0)
                body->velocity.x--;
            else if (body->velocity.x < 0)
                body->velocity.x++;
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

static const int16_t SIN_Q14[65] = {
    0,     402,   804,   1205,  1606,  2006,  2404,  2801,  3196,  3590,  3981,
    4370,  4756,  5139,  5520,  5897,  6270,  6639,  7005,  7366,  7723,  8076,
    8423,  8765,  9102,  9434,  9760,  10080, 10394, 10702, 11003, 11297, 11585,
    11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256,
    14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893,
    15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384};

static int16_t sin_from_idx(uint8_t idx) {
    // idx is in [0, 255] representing [0, 360) degrees
    uint8_t quadrant = (uint8_t)(idx >> 6);
    uint8_t offset = (uint8_t)(idx & 63u);

    switch (quadrant) {
    case 0:
        return SIN_Q14[offset];
    case 1:
        return SIN_Q14[64u - offset];
    case 2:
        return (int16_t)(-SIN_Q14[offset]);
    default:
        return (int16_t)(-SIN_Q14[64u - offset]);
    }
}

static void fp_sincos(int16_t theta_fp, int16_t *out_sin, int16_t *out_cos) {
    // Normalize theta_fp to [0, DEG_TO_FP(360))
    int32_t norm = theta_fp % DEG_TO_FP(360);
    if (norm < 0) {
        norm += DEG_TO_FP(360);
    }

    // Map [0, 23040) -> [0, 255]
    uint8_t idx = (uint8_t)((norm * 256) / DEG_TO_FP(360));
    *out_sin = sin_from_idx(idx);
    *out_cos = sin_from_idx((uint8_t)(idx + 64u)); // cos(x) = sin(x + 90 deg)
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
    child->theta = (int16_t)((parent->theta + child->omega) % DEG_TO_FP(360));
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

void tick_physics(void) {
    num_player_hits = 0; // Reset player hits for this tick

    // update player position based on velocity and speed
    tick_physics_integrate_velocities();

    // update other objects' positions based on their velocities and speed
    // check collisions between player and objects
    // register hazard hits
}
