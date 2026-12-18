/**
PHYSICS ENGINE IS A TICK BASED SIMULATION, STATIC ARRAY SETUP, AND FIXED
POINT MATH FOR PIC24F

Coordinates match 2D screen coordinates, with the following axes:
X -> LEFT/RIGHT positive to the right
Y -> UP/DOWN positive downwards
Z -> FORWARD/BACKWARD positive forward (into the screen)

*/
#ifndef PHYSICS_H
#define PHYSICS_H

#include "collision.h"
#include "fp_math.h"
#include <stdbool.h>
#include <stdint.h>

// #define TICK_RATE 60u // Ticks per second 60Hz

#define MAX_PLAYERS 1u  // Maximum number of players in the world
#define MAX_OBJECTS 32u // Maximum number of objects in the world

// BECAUSE ITS A PIC24F, HAVE TO USE FIXEDPOINT THEN CONVERT TO PIXELS FOR
// RENDERING.

#define GRAVITY ((fp6_t)3)            // px/tick^2
#define MAX_VELOCITY PX_TO_FP(10)     // 10.0 px/tick (640)
#define JUMP_VELOCITY ((fp6_t) - 384) // -6.0 px/tick upward impulse

// Object references used to grab or modify the specific object in the wold
typedef struct {
    uint8_t index; // Slot index in world.objects (0 .. MAX_OBJECTS - 1), or
                   // 0xFF if invalid
    uint8_t generation; // Incremented each time a slot is reused
} ObjectRef;

// Player references used to grab or modify the specific player in the world
typedef ObjectRef PlayerRef; // Alias for player object reference (since
                             // promotion errors this is handy)

#define INVALID_OBJECT_REF ((ObjectRef){.index = 0xFFu, .generation = 0u})
#define INVALID_PLAYER_REF ((PlayerRef){.index = 0xFFu, .generation = 0u})

static inline bool object_ref_is_valid(ObjectRef ref) {
    return (ref.index < MAX_OBJECTS) && (ref.generation != 0);
}

static inline bool player_ref_is_valid(PlayerRef ref) {
    return (ref.index < MAX_PLAYERS) && (ref.generation != 0);
}

// Object states
typedef enum {
    INACTIVE, // Object is inactive and does not move or collide (e.g.,
              // despawned)
    ACTIVE,   // Object is active rigid body and is affected by physics (e.g.,
              // player, dynamic object)
    STATIC,   // Object is static and does not move, but can be collided with
              // (e.g., walls, floors)
    GHOST,    // Object is a ghost and can move but does not collide (e.g.,
              // projectiles, trigger zones)
} ObjectState;

// RELATIVE TO ITS ORIGIN, NOT WORLD COORDINATES

typedef struct {
    ObjectRef parent; // Reference to parent object, if any (for hierarchical
                      // movement)
    Vector3 local_offset; // Local offset from parent object, if any
    angle_t local_roll;
} ParentedObject;

typedef struct {
    ParentedObject
        parented; // Optional parented object data.
                  //  GRANDPARENTING WILL HAVE 1 TICK DELAY,
                  //  GREAT GRANDPARENTING WILL HAVE 2 TICK, ETC. (no
                  //  looping setup to promote speed, can change if necessary)
    Vector3 position;     // World position of the object
    Vector3 velocity;     // World velocity of the object
    angle_t roll;         // roll angle (65536 = 360 degrees)
    angle_t omega;        // roll added per tick
    bool gravity_enabled; // If true, object is affected by gravity
    bool drag_enabled;    // If true, object is affected by drag
} RigidBody;

typedef struct {
    ObjectState state;
    Collider collider;
    enum { TERRAIN, PICKUP, BARRIER } kind; /* zero defaults to terrain */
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

/**
 * Initialize the physics engine, setting up the world state and preparing for
 * simulation. This function should be called once at the start of the program.
 */
void physics_init(void);

/**
 * Tick the physics engine, updating the state of all objects and players in the
 * world. This function should be called at a fixed rate (e.g., 60Hz) to ensure
 * consistent simulation. It handles movement, collision detection, and
 * resolution.
 */
void tick_physics(void);

/**
 * Result of spawning an object in the physics world
 */
typedef struct {
    ObjectRef ref;  // Reference to the spawned object, or INVALID_OBJECT_REF if
                    // spawn failed
    SpawnError err; // Error code indicating the result of the spawn operation
} ObjectSpawnResult;

// Spawn results for players
typedef ObjectSpawnResult PlayerSpawnResult; // Alias for player spawn result

/**
 * Spawn a new player in the world
 * @param player_object Pointer to the PhysicsObject representing the player to
 * spawn
 * @return PlayerSpawnResult containing the reference to the spawned player and
 * any error code
 */
PlayerSpawnResult physics_spawn_player(const PhysicsObject *player_object);

/**
 * Spawn a new object in the world
 * @param object Pointer to the PhysicsObject representing the object to spawn
 * @return ObjectSpawnResult containing the reference to the spawned object and
 * any error code
 */
ObjectSpawnResult physics_spawn_object(const PhysicsObject *object);

/**
 * Despawn a player from the world, returns false if the ref is invalid
 * @param ref Reference to the player to despawn
 * @return true if the player was successfully despawned, false otherwise
 */
bool physics_despawn_player(PlayerRef ref);

/**
 * Despawn all players from the world, returns false if any ref is invalid
 * @return true if all players were successfully despawned, false otherwise
 */
bool physics_despawn_all_players(void);

/**
 * Despawn an object from the world, returns false if the ref is invalid
 * @param ref Reference to the object to despawn
 * @return true if the object was successfully despawned, false otherwise
 */
bool physics_despawn_object(ObjectRef ref);

/**
 * Despawn all objects from the world, returns false if any ref is invalid
 * @return true if all objects were successfully despawned, false otherwise
 */
bool physics_despawn_all_objects(void);

/**
 * Get the number of active players in the world
 * @return Number of active players
 */
uint8_t physics_get_num_players(void);

/**
 * Get the number of active objects in the world
 * @return Number of active objects
 */
uint8_t physics_get_num_objects(void);

/**
 * Apply input to a specific player in the world, if it exists. For infinite
 * scrolling see the function physics_set_scroll_speed
 * @param player Reference to the player to apply input to
 * @param input Velocity vector to apply to the player
 */
void physics_apply_player_input(const PlayerRef player, Vector3 input);

/* Course top-surface contact: change Y velocity only. */
bool physics_set_player_vertical(PlayerRef player, fp6_t y, fp6_t velocity_y);

/**
 * Apply input to a specific object in the world, if it exists. For infinite
 * scrolling see the function physics_set_scroll_speed
 * @param object Reference to the object to apply input to
 * @param input Velocity vector to apply to the object
 * @param omega Angular velocity to apply to the object
 * @return true if the object was successfully updated, false if the reference
 * is invalid
 */
bool physics_apply_object_input(const ObjectRef object, Vector3 input,
                                angle_t omega);

/**
 * Check if a player is currently colliding with a specific object
 * @param player Reference to the player to check
 * @param object Reference to the object to check against
 * @return true if the player is colliding with the object, false otherwise
 */
bool physics_is_player_hitting(PlayerRef player, ObjectRef ref);

/**
 * Get the list of objects that a player is currently colliding with
 * @param player Reference to the player to check
 * @param out_count Pointer to a variable to store the number of hits (can be
 * NULL)
 * @return Pointer to an array of ObjectRef representing the objects the player
 * is colliding with
 */
const ObjectRef *physics_get_player_hits(PlayerRef player, uint8_t *out_counts);

/**
 * Set the scroll speed of the world. The scroll speed moves all objects in the
 * world along the negative Z-axis at a constant rate. This is used for the
 * infinite scrolling effect while the player moves forward.
 * @param speed The new scroll speed to set
 */
void physics_set_scroll_speed(int16_t speed);

// Read-only state access for rendering & unit tests

/**
 * Get a pointer to a player object by reference, returns NULL if ref is invalid
 * @param player Reference to the player to retrieve
 * @return Pointer to the PhysicsObject representing the player, or NULL if the
 * reference is invalid
 */
const PhysicsObject *physics_get_player_by_ref(PlayerRef player);

/**
 * Get a pointer to an object by reference, returns NULL if ref is invalid
 * @param ref Reference to the object to retrieve
 * @return Pointer to the PhysicsObject representing the object, or NULL if the
 * reference is invalid
 */
const PhysicsObject *physics_get_player_by_idx(uint8_t index);

/**
 * Get a pointer to an object by reference, returns NULL if ref is invalid
 * @param ref Reference to the object to retrieve
 * @return Pointer to the PhysicsObject representing the object, or NULL if the
 * reference is invalid
 */
const PhysicsObject *
physics_get_object_by_ref(ObjectRef ref); // returns NULL if ref is invalid

/**
 * Get a pointer to an object by index, returns NULL if index is out of bounds
 * @param index Index of the object to retrieve (0 .. MAX_OBJECTS - 1)
 * @return Pointer to the PhysicsObject representing the object, or NULL if the
 * index is out of bounds
 */
const PhysicsObject *physics_get_object_by_idx(uint8_t index);

/**
 * Get the current scroll speed of the world
 * @return The current scroll speed
 */
int16_t physics_get_scroll_speed(void);

#endif // PHYSICS_H
