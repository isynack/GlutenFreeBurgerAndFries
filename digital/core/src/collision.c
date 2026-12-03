

#include "collision.h"
#include "fp_math.h"

static bool point_in_sphere(Vector3 sphere_center, fp6_t radius,
                            Vector3 point) {
    // Calculate the squared distance between the point and the sphere center
    // need to promote to pro to avoid overflow when squaring
    fp6_pro_t dx = (fp6_pro_t)point.x - (fp6_pro_t)sphere_center.x;
    fp6_pro_t dy = (fp6_pro_t)point.y - (fp6_pro_t)sphere_center.y;
    fp6_pro_t dz = (fp6_pro_t)point.z - (fp6_pro_t)sphere_center.z;

    fp6_pro_t dist_sq = dx * dx + dy * dy + dz * dz;
    fp6_pro_t radius_sq = (fp6_pro_t)radius * radius;

    // Check if the squared distance is less than or equal to the squared radius
    return dist_sq <= radius_sq;
}

static Vector3 closest_point_on_sphere(Vector3 sphere_center, fp6_t radius,
                                       Vector3 point) {
    fp6_pro_t dx = (fp6_pro_t)point.x - sphere_center.x;
    fp6_pro_t dy = (fp6_pro_t)point.y - sphere_center.y;
    fp6_pro_t dz = (fp6_pro_t)point.z - sphere_center.z;
    fp6_pro_t dist_sq = dx * dx + dy * dy + dz * dz;
    fp6_pro_t r = radius;

    if (dist_sq <= r * r || dist_sq == 0) {
        return point;
    }

    fp6_t dist = fp6_sqrt_pro(dist_sq);
    Vector3 out;
    out.x = (fp6_t)(sphere_center.x + (dx * r) / dist);
    out.y = (fp6_t)(sphere_center.y + (dy * r) / dist);
    out.z = (fp6_t)(sphere_center.z + (dz * r) / dist);
    return out;
}

Vector3 collision_closest_point(const Collider *col, Vector3 pos, Vector3 pt) {
    switch (col->type) {
    case SPHERE:
        return closest_point_on_sphere(pos, col->shape.sphere.radius, pt);
    default:
        return pos; // Default to returning the collider's position
    }
}

bool collision_point_in_collider(const Collider *col, Vector3 pos, Vector3 pt) {
    switch (col->type) {
    case SPHERE:
        return point_in_sphere(pos, col->shape.sphere.radius, pt);
    default:
        return false; // Default to false for unsupported collider types
    }
}

bool collision_check(const Collider *a, Vector3 pos_a, const Collider *b,
                     Vector3 pos_b) {
    Vector3 pA = collision_closest_point(a, pos_a, pos_b);
    Vector3 pB = collision_closest_point(b, pos_b, pA);
    pA = collision_closest_point(a, pos_a, pB);

    return collision_point_in_collider(b, pos_b, pA);
}
