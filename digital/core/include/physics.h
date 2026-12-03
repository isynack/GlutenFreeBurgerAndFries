
// PHYSICS ENGINE IS A TICK BASED SIMULATION, STATIC ARRAY SETUP, AND FIXED
// POINT MATH FOR PIC24F
//
// X -> LEFT/RIGHT positive to the right
// Y -> UP/DOWN positive downwards
// Z -> FORWARD/BACKWARD positive forward (into the screen)

#ifndef PHYSICS_H
#define PHYSICS_H

#include "collision.h"
#include "fp_math.h"
#include <stdbool.h>
#include <stdint.h>

#define TICK_RATE 60u // Ticks per second 60Hz

#define MAX_PLAYERS 1u  // Maximum number of players in the world
#define MAX_OBJECTS 32u // Maximum number of objects in the world

// BECAUSE ITS A PIC24F, HAVE TO USE FIXEDPOINT THEN CONVERT TO PIXELS FOR
// RENDERING.

#define GRAVITY ((fp6_t)32)           // 0.5 px/tick^2
#define MAX_VELOCITY PX_TO_FP(10)     // 10.0 px/tick (640)
#define JUMP_VELOCITY ((fp6_t) - 384) // -6.0 px/tick upward impulse

typedef struct {
    uint8_t index; // Slot index in world.objects (0 .. MAX_OBJECTS - 1), or
                   // 0xFF if invalid
    uint8_t generation; // Incremented each time a slot is reused
} ObjectRef;

typedef ObjectRef PlayerRef; // Alias for player object reference (since
                             // promotion errors this is handy)

#define INVALID_OBJECT_REF ((ObjectRef){.index = 0xFFu, .generation = 0u})
#define INVALID_PLAYER_REF ((PlayerRef){.index = 0xFFu, .generation = 0u})

static inline bool object_ref_is_valid(ObjectRef ref) {
    return ref.index < MAX_OBJECTS;
}

static inline bool player_ref_is_valid(PlayerRef ref) {
    return ref.index < MAX_PLAYERS;
}

// Object states
typedef enum {
    INACTIVE, // Object is inactive and does not move or collide
    ACTIVE,   // Object is active rigid body and is affected by physics
    STATIC,   // Object is static and does not move, but can be collided with
    GHOST,    // Object is a ghost and can move but does not collide
} ObjectState;

// RELATIVE TO ITS ORIGIN, NOT WORLD COORDINATES

typedef struct {
    ObjectRef parent; // Reference to parent object, if any (for hierarchical
                      // movement)
    Vector3 local_offset; // Local offset from parent object, if any
} ParentedObject;

typedef struct {
    ParentedObject parented; // Optional parented object data.
                             //  FORGOT TO MENTION,
                             //  BUT GRANDPARENTING WILL HAVE 1 TICK DELAY,
                             //  GREAT GRANDPARENTING WILL HAVE 2 TICK, ETC. (no
                             //  looping setup to promote speed, can change no)
    Vector3 position;
    Vector3 velocity;
    fp6_t theta;          // correlates to roll
    fp6_t omega;          // angular velocity of roll
    bool gravity_enabled; // If true, object is affected by gravity
    bool drag_enabled;    // If true, object is affected by drag
} RigidBody;

typedef struct {
    ObjectState state;
    Collider collider;
} Object;

typedef struct {
    RigidBody body;
    Object object;
} PhysicsObject;

// I like rust too much I'm sorry yall
typedef enum {
    SPAWN_OK = 0,
    SPAWN_ERR_FULL,
    SPAWN_ERR_INVALID_TYPE
} SpawnError;

// Initialize the physics world and player object
SpawnError physics_init(void);

// Advance the physics simulation by one tick
void tick_physics(void);

typedef struct {
    ObjectRef ref;
    SpawnError err;
} ObjectSpawnResult;

typedef ObjectSpawnResult PlayerSpawnResult; // Alias for player spawn result

// Spawn a new player object in the world
PlayerSpawnResult physics_spawn_player(const PhysicsObject *player_object);

// Spawn a new object in the world
ObjectSpawnResult physics_spawn_object(const PhysicsObject *object);

// Despawn a player object from the world, returns false if the ref is invalid
bool physics_despawn_player(PlayerRef ref);

// Despawn all player objects from the world, returns false if any ref is
// invalid
bool physics_despawn_all_players(void);

// Despawn an object from the world, returns false if the ref is invalid
bool physics_despawn_object(ObjectRef ref);

// Despawn all objects from the world, returns false if any ref is invalid
bool physics_despawn_all_objects(void);

uint8_t physics_get_num_players(void);

uint8_t physics_get_num_objects(void);

// Apply input to the player object
void physics_apply_player_input(const PlayerRef player, Vector3 input);

// Apply input to a specific object in the world, if it exists
bool physics_apply_object_input(const ObjectRef object, Vector3 input,
                                fp6_t omega);

// Check if the player is colliding with a specific object
bool physics_is_player_hitting(PlayerRef player, ObjectRef ref);

// Get a list of object references that the player is currently colliding with,
// and the number of hits.
const ObjectRef *physics_get_player_hits(PlayerRef player, uint8_t *out_counts);

// Set the travel speed of the world
void physics_set_scroll_speed(int16_t speed);

// Read-only state access for rendering & unit tests

// Get a pointer to a player object by reference, returns NULL if ref is invalid
const PhysicsObject *physics_get_player_by_ref(PlayerRef player);

// Get a pointer to a player object by index, returns NULL if index is invalid
const PhysicsObject *physics_get_player_by_idx(uint8_t index);

// Get a pointer to an object by reference, returns NULL if ref is invalid
const PhysicsObject *
physics_get_object_by_ref(ObjectRef ref); // returns NULL if ref is invalid

// Get a pointer to an object by index, returns NULL if index is invalid
const PhysicsObject *physics_get_object_by_idx(uint8_t index);

// Get the current speed of the world
int16_t physics_get_scroll_speed(void);

#endif // PHYSICS_H
