
#ifndef COLLISION_H
#define COLLISION_H

#include "fp_math.h"
#include <stdbool.h>

// I finally get to use a tagged union :)
typedef enum {
    SPHERE = 0,
    RECTANGLE,
    RAMP, // Sloped triangular prism for jump ramps
    DIAMOND,
} ColliderType;

typedef struct {
    union {
        struct {
            fp6_t radius;
        } sphere;
        struct {
            fp6_t half_w, half_h, half_d; // 3D axis-aligned box
        } rectangle;
        struct {
            fp6_t half_w; // Lane width (X)
            fp6_t height; // Peak height at the top of the ramp (Y or Z)
            fp6_t length; // Forward run length along scroll axis (Z or Y)
        } ramp;
        struct {
            fp6_t half_w, half_h, half_d; // 3D axis-aligned diamond prism
        } diamond;
    } shape;
    ColliderType type;
} Collider;

typedef struct {
    bool hit;
    bool unknown_delta; // IF for whatever reason the origins pass through the
                        // volume before the tick applies
    Vector3 delta;      // Exact translation vector to separate A from B
} ContactInfo;

// Closest point on (or inside) collider at `pos` to world-space point `pt`
Vector3 collision_closest_point(const Collider *col, Vector3 pos, Vector3 pt);

// True if world-space point `pt` lies inside or on the boundary of collider at
// `pos`
bool collision_point_in_collider(const Collider *col, Vector3 pos, Vector3 pt);

// True if two convex colliders overlap
ContactInfo collision_check(const Collider *a, Vector3 pos_a, const Collider *b,
                            Vector3 pos_b);

#endif // COLLISION_H
