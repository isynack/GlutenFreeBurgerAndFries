
#ifndef COLLISION_H
#define COLLISION_H

#include "fp_math.h"
#include <stdbool.h>

// I finally get to use a tagged union :)
typedef enum {
    SPHERE = 0, // 3D sphere (player)
    RECTANGLE,  // Axis-aligned box (platform, obstacles, walls)
    RAMP,       // Sloped triangular prism for jump ramps
    DIAMOND,    // Diamond prism (octahedron) with axis-aligned bounding box
                // (coins)
} ColliderType;

// 3D convex collider types
typedef struct {
    union {
        struct {
            fp6_t radius; // 3D sphere radius
        } sphere;         // 3D sphere
        struct {
            fp6_t half_w, half_h, half_d; // 3D axis-aligned box
        } rectangle;                      // 3D axis-aligned box (AABB)
        struct {
            fp6_t half_w; // Lane width (X)
            fp6_t height; // Peak height at the top of the ramp (Y)
            fp6_t length; // Forward run length along scroll axis (Z)
        } ramp;           // 3D triangular prism ramp (sloped along Z)
        struct {
            fp6_t half_w, half_h, half_d; // 3D axis-aligned diamond prism
        } diamond; // 3D diamond prism (octahedron) with axis-aligned bounding
                   // box
    } shape;
    ColliderType type; // Type of collider (sphere, rectangle, ramp, diamond)
} Collider;

typedef struct {
    bool hit;           // True if the two colliders overlap
    bool unknown_delta; // IF for whatever reason the origins pass through the
                        // volume before the tick applies
    Vector3 delta;      // Exact translation vector to separate A from B
} ContactInfo;

// Closest point on (or inside) collider at `pos` to world-space point `pt`
Vector3 collision_closest_point(const Collider *col, Vector3 pos, angle_t roll,
                                Vector3 pt);

// True if world-space point `pt` lies inside or on the boundary of collider at
// `pos`
bool collision_point_in_collider(const Collider *col, Vector3 pos, angle_t roll,
                                 Vector3 pt);

// True if two convex colliders overlap
ContactInfo collision_check(const Collider *a, Vector3 pos_a, angle_t roll_a,
                            const Collider *b, Vector3 pos_b, angle_t roll_b);

#endif // COLLISION_H
