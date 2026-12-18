#include "physics.h"
#include <stddef.h>

typedef struct {
    PhysicsObject players[MAX_PLAYERS];
    PhysicsObject objects[MAX_OBJECTS];
    int16_t speed;
} PhysicsWorld;

static PhysicsWorld world;
// making sure dead references dont hit
static uint8_t object_generations[MAX_OBJECTS];
static uint8_t player_generations[MAX_PLAYERS];
// references to objects that the player is currently colliding with
// refreshed every tick
static ObjectRef player_hits[MAX_PLAYERS][MAX_OBJECTS];
static uint8_t num_player_hits[MAX_PLAYERS];

void physics_init(void) {

    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        world.players[i].object.state = INACTIVE;
        num_player_hits[i] = 0;
        player_generations[i] = 0;
    }
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        world.objects[i].object.state = INACTIVE;
        object_generations[i] = 0;
    }

    world.speed = 0;

    return;
}

PlayerSpawnResult physics_spawn_player(const PhysicsObject *player) {
    if (player == NULL) {
        return (PlayerSpawnResult){.ref = INVALID_PLAYER_REF,
                                   .err = SPAWN_ERR_INVALID_TYPE};
    }

    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        if (world.players[i].object.state == INACTIVE) {
            world.players[i] = *player;
            player_generations[i]++;
            return (PlayerSpawnResult){
                .ref = (PlayerRef){.index = i,
                                   .generation = player_generations[i]},
                .err = SPAWN_OK};
        }
    }

    return (PlayerSpawnResult){.ref = INVALID_PLAYER_REF,
                               .err = SPAWN_ERR_FULL};
}

ObjectSpawnResult physics_spawn_object(const PhysicsObject *template_obj) {
    if (template_obj == NULL) {
        return (ObjectSpawnResult){.ref = INVALID_OBJECT_REF,
                                   .err = SPAWN_ERR_INVALID_TYPE};
    }

    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        if (world.objects[i].object.state == INACTIVE) {
            world.objects[i] = *template_obj;
            if (++object_generations[i] == 0) ++object_generations[i]; /* zero is invalid */
            return (ObjectSpawnResult){
                .ref = (ObjectRef){.index = i,
                                   .generation = object_generations[i]},
                .err = SPAWN_OK};
        }
    }

    return (ObjectSpawnResult){.ref = INVALID_OBJECT_REF,
                               .err = SPAWN_ERR_FULL};
}

PhysicsObject *physics_get_player_by_ref_mut(PlayerRef ref) {
    if (!player_ref_is_valid(ref)) {
        return NULL; // Invalid index
    }
    if (player_generations[ref.index] != ref.generation ||
        world.players[ref.index].object.state == INACTIVE) {
        return NULL; // Handle is stale; player already despawned
    }
    return &world.players[ref.index];
}

uint8_t *physics_get_num_player_hits_mut(PlayerRef ref) {
    if (!player_ref_is_valid(ref)) {
        return 0; // Invalid index
    }
    if (player_generations[ref.index] != ref.generation ||
        world.players[ref.index].object.state == INACTIVE) {
        return 0; // Handle is stale; player already despawned
    }
    return &num_player_hits[ref.index];
}

ObjectRef *physics_get_player_hits_mut(PlayerRef ref, uint8_t *out_count) {
    if (!player_ref_is_valid(ref)) {
        if (out_count != NULL) {
            *out_count = 0;
        }
        return NULL; // Invalid index
    }
    if (player_generations[ref.index] != ref.generation ||
        world.players[ref.index].object.state == INACTIVE) {
        if (out_count != NULL) {
            *out_count = 0;
        }
        return NULL; // Handle is stale; player already despawned
    }
    if (out_count != NULL) {
        *out_count = num_player_hits[ref.index];
    }
    return player_hits[ref.index];
}

PhysicsObject *physics_get_object_by_ref_mut(ObjectRef ref) {
    if (!object_ref_is_valid(ref)) {
        return NULL; // Invalid index
    }
    if (object_generations[ref.index] != ref.generation ||
        world.objects[ref.index].object.state == INACTIVE) {
        return NULL; // Handle is stale; object already despawned
    }
    return &world.objects[ref.index];
}

bool physics_despawn_player(PlayerRef ref) {
    PhysicsObject *player = physics_get_player_by_ref_mut(ref);
    if (player == NULL) {
        return false; // Invalid reference or already despawned
    }

    player->object.state = INACTIVE;
    return true;
}

bool physics_despawn_object(ObjectRef ref) {
    PhysicsObject *obj = physics_get_object_by_ref_mut(ref);
    if (obj == NULL) {
        return false; // Invalid reference or already despawned
    }

    obj->object.state = INACTIVE;
    return true;
}

bool physics_despawn_all_players(void) {
    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        world.players[i].object.state = INACTIVE;
    }
    return true;
}

bool physics_despawn_all_objects(void) {
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        world.objects[i].object.state = INACTIVE;
    }
    return true;
}

uint8_t physics_get_num_players(void) {
    uint8_t count = 0;
    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        if (world.players[i].object.state != INACTIVE) {
            count++;
        }
    }
    return count;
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

void physics_apply_player_input(PlayerRef player, Vector3 input) {
    PhysicsObject *player_obj = physics_get_player_by_ref_mut(player);
    if (player_obj == NULL) {
        return; // Invalid reference or already despawned
    }

    player_obj->body.velocity = input;
}

bool physics_set_player_vertical(PlayerRef player, fp6_t y, fp6_t velocity_y) {
    PhysicsObject *obj = physics_get_player_by_ref_mut(player);
    if (obj == NULL) return false;
    obj->body.position.y = y;
    obj->body.velocity.y = velocity_y;
    return true;
}

bool physics_apply_object_input(ObjectRef ref, Vector3 velocity,
                                angle_t omega) {
    PhysicsObject *obj = physics_get_object_by_ref_mut(ref);
    if (obj == NULL) {
        return false; // Invalid reference or already despawned
    }
    obj->body.velocity = velocity;
    obj->body.omega = omega;
    return true;
}

bool physics_is_player_hitting(PlayerRef player, ObjectRef ref) {
    uint8_t count = 0;
    const ObjectRef *hits = physics_get_player_hits(player, &count);
    if (hits == NULL || count == 0) {
        return false;
    }

    for (uint8_t i = 0; i < count; i++) {
        if (hits[i].index == ref.index &&
            hits[i].generation == ref.generation) {
            return true;
        }
    }
    return false;
}

const ObjectRef *physics_get_player_hits(PlayerRef player, uint8_t *out_count) {
    return physics_get_player_hits_mut(player, out_count);
}

void physics_set_scroll_speed(int16_t speed) { world.speed = speed; }

const PhysicsObject *physics_get_player_by_ref(PlayerRef player) {
    return physics_get_player_by_ref_mut(player);
}

const PhysicsObject *physics_get_object_by_idx(uint8_t index) {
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
    if (object_generations[ref.index] != ref.generation ||
        world.objects[ref.index].object.state == INACTIVE) {
        return NULL; // Handle is stale; object already despawned
    }
    return &world.objects[ref.index];
}

ObjectRef physics_get_object_ref(uint8_t index) {
    return (ObjectRef){.index = index, .generation = object_generations[index]};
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
                (fp6_t)(body->velocity.x + ((body->velocity.x > 0) ? -1 : 1));
        } else {
            body->velocity.x = body->velocity.x - drag;
        }
    }

    // Integrate positions 1 tick
    body->position = vec3_add(body->position, body->velocity);

    // Integrate roll angle s.th. binary angles wrap on overflow
    body->roll = (angle_t)(body->roll + body->omega);
}

// I UNDERSTAND THIS NOW!!!!!
static void follow_parent(RigidBody *child, const RigidBody *parent) {
    Vector2 offset = {child->parented.local_offset.x,
                      child->parented.local_offset.y};
    Vector2 rotated = fp6_rotate_vector_2d(offset, parent->roll);

    Vector3 new_offset = {
        .x = rotated.x, .y = rotated.y, .z = child->parented.local_offset.z};

    child->position = vec3_add(parent->position, new_offset);

    child->parented.local_roll =
        (angle_t)(child->parented.local_roll + child->omega);
    child->roll = (angle_t)(parent->roll + child->parented.local_roll);
}

static bool object_moves(const ObjectState *state) {
    switch (*state) {
    case INACTIVE:
    case STATIC:
        return false;
    case ACTIVE:
    case GHOST:
        return true;
    default:
        return false;
    }
}

static bool object_collides(const ObjectState *state) {
    switch (*state) {
    case INACTIVE:
    case GHOST:
        return false;
    case ACTIVE:
    case STATIC:
        return true;
    default:
        return false;
    }
}

void tick_physics_integrate_velocities(void) {
    // Player integration
    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        PhysicsObject *player = &world.players[i];
        if (object_moves(&player->object.state)) {
            integrate_velocities(&player->body);
        }
    }

    // Independent objects (integrate velocity for moving objects + world scroll
    // for all active/static/ghost objects)
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        PhysicsObject *obj = &world.objects[i];
        if (obj->object.state == INACTIVE) {
            continue;
        }

        if (object_ref_is_valid(obj->body.parented.parent)) {
            // Verify parent still exists; if despawned, delete child
            // immediately
            if (physics_get_object_by_ref(obj->body.parented.parent) == NULL) {
                obj->object.state = INACTIVE;
            }
            continue;
        }

        if (object_moves(&obj->object.state)) {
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

// Collides objects, if resolve true will move a out of the collision zone
static bool collide_objects(PhysicsObject *a, const PhysicsObject *b,
                            bool resolve) {
    ContactInfo hit =
        collision_check(&a->object.collider, a->body.position, a->body.roll,
                        &b->object.collider, b->body.position, b->body.roll);

    if (!hit.hit) {
        return false;
    }

    // if neither of them have collisions enabled, no resolvings happen
    if (!object_collides(&a->object.state) &&
        !object_collides(&b->object.state)) {
        resolve = false;
    }
    if (!resolve) {
        return true;
    }

    // past this point its resolving a hit collision
    // Move A away instead of B
    a->body.position = vec3_add(a->body.position, hit.delta);

    // Only deflect velocity if moving INTO the surface (dot < 0)
    if (vec3_dot(a->body.velocity, hit.delta) < 0) {
        Vector3 v_normal = vec3_project(a->body.velocity, hit.delta);
        a->body.velocity = vec3_subtract(a->body.velocity, v_normal);
    }

    return true;
}

void reset_players_hits(void) {
    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        num_player_hits[i] = 0;
    }
}

void tick_physics_check_collisions(void) {
    reset_players_hits();

    for (uint8_t i_p = 0; i_p < MAX_PLAYERS; i_p++) {
        PhysicsObject *player = &world.players[i_p];
        if (!object_collides(&player->object.state)) {
            continue;
        }

        uint8_t hit_idx = 0;
        // Check collisions between player and objects
        for (uint8_t i_o = 0; i_o < MAX_OBJECTS; i_o++) {
            PhysicsObject *obj = &world.objects[i_o];
            if (obj->object.state == INACTIVE) {
                continue;
            }

            bool resolve = object_collides(&obj->object.state);
            if (collide_objects(player, obj, resolve)) {
                player_hits[i_p][hit_idx] = physics_get_object_ref(i_o);
                hit_idx++;
                num_player_hits[i_p] += 1;
            }
        }
    }
}

void tick_physics(void) {
    // update player position based on velocity and speed
    tick_physics_integrate_velocities();

    // update other objects' positions based on their velocities and speed
    // check collisions between player and objects
    // register hazard hits
    tick_physics_check_collisions();
}
