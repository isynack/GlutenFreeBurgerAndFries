
// PHYSICS ENGINE IS A TICK BASED SIMULATION, STATIC ARRAY SETUP, AND FIXED
// POINT MATH FOR PIC24F
//
// X -> LEFT/RIGHT positive to the right
// Y -> UP/DOWN positive downwards
// Z -> FORWARD/BACKWARD positive forward (into the screen)

#ifndef PHYSICS_H
#define PHYSICS_H

#include <stdbool.h>
#include <stdint.h>

#define TICK_RATE 60u // Ticks per second 60Hz

#define MAX_OBJECTS 32u // Maximum number of objects in the world

// BECAUSE ITS A PIC24F, HAVE TO USE FIXEDPOINT THEN CONVERT TO PIXELS FOR
// RENDERING.

#define FP_SHIFT 6
#define FP_SCALE (1 << FP_SHIFT) // 64 sub-pixels = 1 pixel

#define PX_TO_FP(px) ((int16_t)((px) * FP_SCALE))
#define FP_TO_PX(fp) ((int16_t)((fp) >> FP_SHIFT))
#define DEG_TO_FP(deg) ((int16_t)((deg) * FP_SCALE))
#define FP_TO_DEG(fp) ((int16_t)((fp) >> FP_SHIFT))

#define GRAVITY ((int16_t)32)         // 0.5 px/tick^2
#define MAX_VELOCITY PX_TO_FP(10)     // 10.0 px/tick (640)
#define JUMP_VELOCITY ((int16_t)-384) // -6.0 px/tick upward impulse

typedef struct {
    uint8_t index; // Slot index in world.objects (0 .. MAX_OBJECTS - 1), or
                   // 0xFF if invalid
    uint8_t generation; // Incremented each time a slot is reused
} ObjectRef;

#define INVALID_OBJECT_REF ((ObjectRef){.index = 0xFFu, .generation = 0u})

static inline bool object_ref_is_valid(ObjectRef ref) {
    return ref.index < MAX_OBJECTS;
}

// Object states
typedef enum {
    INACTIVE, // Object is inactive and does not move or collide
    ACTIVE,   // Object is active rigid body and is affected by physics
    STATIC,   // Object is static and does not move, but can be collided with
    GHOST,    // Object is a ghost and can move but does not collide
} ObjectState;

// 3D vector,
typedef struct {
    int16_t x, y, z;
} Vector3;

// RELATIVE TO ITS ORIGIN, NOT WORLD COORDINATES

typedef struct {
    ObjectRef parent; // Reference to parent object, if any (for hierarchical
                      // movement)
    Vector3 local_offset; // Local offset from parent object, if any
} ParentedObject;

typedef struct {
    ParentedObject parented; // Optional parented object data
    Vector3 position;
    Vector3 velocity;
    int16_t theta;        // correlates to roll
    int16_t omega;        // angular velocity of roll
    bool gravity_enabled; // If true, object is affected by gravity
    bool drag_enabled;    // If true, object is affected by drag
} RigidBody;

// I finally get to use a tagged union :)
typedef enum {
    CIRCLE = 0,
    RECTANGLE,
    RAMP, // Sloped triangular prism for jump ramps
    DIAMOND,
} ColliderType;

typedef struct {
    union {
        struct {
            int16_t radius;
        } circle;
        struct {
            int16_t half_w, half_h, half_d; // 3D axis-aligned box
        } rectangle;
        struct {
            int16_t half_w; // Lane width (X)
            int16_t height; // Peak height at the top of the ramp (Y or Z)
            int16_t length; // Forward run length along scroll axis (Z or Y)
        } ramp;
        struct {
            int16_t half_w, half_h, half_d; // 3D axis-aligned diamond prism
        } diamond;
    } shape;
    ColliderType type;
} Collider;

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
SpawnError physics_init(const PhysicsObject *object);

// Advance the physics simulation by one tick
void tick_physics(void);

typedef struct {
    ObjectRef ref;
    SpawnError err;
} SpawnResult;

// Spawn a new object in the world
SpawnResult physics_spawn_object(const PhysicsObject *object);

// Despawn an object from the world, returns false if the ref is invalid
bool physics_despawn_object(ObjectRef ref);

// Despawn all objects from the world, returns false if any ref is invalid
bool physics_despawn_all_objects(void);

uint8_t physics_get_num_objects(void);

// Apply input to the player object
void physics_apply_player_input(Vector3 input);

// Apply input to a specific object in the world, if it exists
bool physics_apply_object_input(const ObjectRef object, Vector3 input,
                                int16_t omega);

// Check if the player is colliding with a specific object
bool physics_is_player_hitting(ObjectRef ref);

// Get a list of object references that the player is currently colliding with,
// and the number of hits.
const ObjectRef *physics_get_player_hits(uint8_t *out_counts);

// Set the travel speed of the world
void physics_set_scroll_speed(int16_t speed);

// Read-only state access for rendering & unit tests

// Get a pointer to the player object
const PhysicsObject *physics_get_player(void);

// Get a pointer to an object by index, returns NULL if index is invalid
const PhysicsObject *physics_get_object(uint8_t index);

// Get a pointer to an object by reference, returns NULL if ref is invalid
const PhysicsObject *
physics_get_object_by_ref(ObjectRef ref); // returns NULL if ref is invalid

// Get the current speed of the world
int16_t physics_get_scroll_speed(void);

// Lookup sin(theta) and cos(theta) in Q1.14 fixed point (16384 = 1.0)
// theta is in Q10.6 degrees [0, DEG_TO_FP(360))
// static void fp_sincos(int16_t theta_fp, int16_t *out_sin, int16_t *out_cos);

#endif // PHYSICS_H
