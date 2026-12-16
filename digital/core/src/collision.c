

#include "collision.h"
#include "fp_math.h"
#include <stddef.h>

static inline Vector3 world_to_local_xy(Vector3 center, angle_t roll,
                                        Vector3 pt) {
    if (roll == 0) {
        return pt;
    }
    Vector3 offset = vec3_subtract(pt, center);
    Vector3 rotated = vec3_rotate_z(offset, (angle_t)(-roll));
    return vec3_add(center, rotated);
}

static inline Vector3 local_to_world_xy(Vector3 center, angle_t roll,
                                        Vector3 local_pt) {
    if (roll == 0) {
        return local_pt;
    }
    Vector3 offset = vec3_subtract(local_pt, center);
    Vector3 rotated = vec3_rotate_z(offset, roll);
    return vec3_add(center, rotated);
}

// Closest 2D point on segment AB to point P (all coordinates in fp6_t)
static Vector2 closest_point_seg_2d(Vector2 a, Vector2 b, Vector2 p) {
    Vector2 ab = vec2_subtract(b, a);
    fp6_pro_t len_sq = vec2_dist_sq(ab);
    if (len_sq == 0) {
        return a;
    }

    Vector2 ap = vec2_subtract(p, a);
    fp6_pro_t dot = vec2_dot(ap, ab);

    if (dot <= 0) {
        return a;
    }
    if (dot >= len_sq) {
        return b;
    }

    Vector2 out;
    out.x = (fp6_t)(a.x + (dot * ab.x) / len_sq);
    out.y = (fp6_t)(a.y + (dot * ab.y) / len_sq);
    return out;
}

// Sphere collision

static bool point_in_sphere(Vector3 sphere_center, fp6_t radius,
                            Vector3 point) {
    // Calculate the squared distance between the point and the sphere center
    Vector3 delta = vec3_subtract(point, sphere_center);
    fp6_pro_t dist_sq = vec3_dist_sq(delta);
    fp6_pro_t radius_sq = (fp6_pro_t)radius * radius;

    // Check if the squared distance is less than or equal to the squared radius
    return dist_sq <= radius_sq;
}

static Vector3 closest_point_on_sphere(Vector3 sphere_center, fp6_t radius,
                                       Vector3 point) {
    Vector3 delta = vec3_subtract(point, sphere_center);
    fp6_pro_t dist_sq = vec3_dist_sq(delta);
    fp6_pro_t r = radius;

    if (dist_sq <= r * r || dist_sq == 0) {
        return point;
    }

    fp6_t dist = fp6_sqrt_pro(dist_sq);
    Vector3Pro scaled_delta = vec3_scale_pro(delta, radius);
    DemoteVector3 demoted = vec3_div_pro(scaled_delta, dist);
    return vec3_add(sphere_center, demoted.res);
}

// Rectangle collision

static bool point_in_rectangle(Vector3 center, fp6_t hw, fp6_t hh, fp6_t hd,
                               Vector3 point) {
    Vector3 delta = vec3_subtract(point, center);
    Vector3 d = vec3_abs(delta);

    return (d.x <= hw) && (d.y <= hh) && (d.z <= hd);
}

static Vector3 closest_point_on_rectangle(Vector3 center, fp6_t hw, fp6_t hh,
                                          fp6_t hd, Vector3 point) {
    Vector3 half = {.x = hw, .y = hh, .z = hd};
    return vec3_clamp(point, vec3_subtract(center, half),
                      vec3_add(center, half));
}

// Diamond collision

static bool point_in_diamond(Vector3 center, fp6_t hw, fp6_t hh, fp6_t hd,
                             Vector3 point) {
    fp6_pro_t dz = fp6_abs_pro((fp6_pro_t)point.z - center.z);
    if (dz > hd) {
        return false;
    }

    fp6_pro_t dx = fp6_abs_pro((fp6_pro_t)point.x - center.x);
    fp6_pro_t dy = fp6_abs_pro((fp6_pro_t)point.y - center.y);
    fp6_pro_t w = hw;
    fp6_pro_t h = hh;

    return (dx * h + dy * w) <= (w * h);
}

static Vector3 closest_point_on_diamond(Vector3 center, fp6_t hw, fp6_t hh,
                                        fp6_t hd, Vector3 point) {
    Vector3 out;
    out.z = fp6_clamp(point.z, (fp6_t)(center.z - hd), (fp6_t)(center.z + hd));

    fp6_pro_t dx = (fp6_pro_t)point.x - center.x;
    fp6_pro_t dy = (fp6_pro_t)point.y - center.y;
    fp6_pro_t ax = fp6_abs_pro(dx);
    fp6_pro_t ay = fp6_abs_pro(dy);
    fp6_pro_t w = hw;
    fp6_pro_t h = hh;

    // Already inside the XY diamond
    if (ax * h + ay * w <= w * h) {
        out.x = point.x;
        out.y = point.y;
        return out;
    }

    // Project (ax, ay) onto the first-quadrant edge from (w, 0) to (0, h)
    Vector2 edge_a = {hw, 0};
    Vector2 edge_b = {0, hh};
    Vector2 q_pt = {(fp6_t)ax, (fp6_t)ay};
    Vector2 proj = closest_point_seg_2d(edge_a, edge_b, q_pt);

    out.x = (fp6_t)(center.x + ((dx < 0) ? -proj.x : proj.x));
    out.y = (fp6_t)(center.y + ((dy < 0) ? -proj.y : proj.y));
    return out;
}

// Ramp collision

static bool point_in_ramp(Vector3 center, fp6_t hw, fp6_t height, fp6_t length,
                          Vector3 point) {
    fp6_pro_t dx = fp6_abs_pro((fp6_pro_t)point.x - center.x);
    if (dx > hw) {
        return false;
    }

    fp6_pro_t z_min = (fp6_pro_t)center.z - (length / 2);
    fp6_pro_t z_max = z_min + length;
    fp6_pro_t y_bot = (fp6_pro_t)center.y + (height / 2);
    fp6_pro_t y_top = y_bot - height;

    if (point.z < z_min || point.z > z_max || point.y < y_top ||
        point.y > y_bot) {
        return false;
    }

    // Y+ is down, so elevation above the ramp base is (y_bot - point.y)
    fp6_pro_t z_rel = (fp6_pro_t)point.z - z_min;
    fp6_pro_t elev = y_bot - point.y;
    return (elev * length) <= (z_rel * height);
}

static Vector3 closest_point_on_ramp(Vector3 center, fp6_t hw, fp6_t height,
                                     fp6_t length, Vector3 point) {
    Vector3 out;
    out.x = fp6_clamp(point.x, (fp6_t)(center.x - hw), (fp6_t)(center.x + hw));

    fp6_t z_min = (fp6_t)(center.z - (length / 2));
    fp6_t z_max = (fp6_t)(z_min + length);
    fp6_t y_bot = (fp6_t)(center.y + (height / 2));
    fp6_t y_top = (fp6_t)(y_bot - height);

    // Check if YZ projection is already inside the ramp right-triangle
    if (point.z >= z_min && point.z <= z_max && point.y >= y_top &&
        point.y <= y_bot) {
        fp6_pro_t z_rel = (fp6_pro_t)point.z - z_min;
        fp6_pro_t elev = (fp6_pro_t)y_bot - point.y;
        if ((elev * length) <= (z_rel * height)) {
            out.y = point.y;
            out.z = point.z;
            return out;
        }
    }

    // Closest point on the 3 YZ triangle edges (packing {z, y} into Vector2)
    Vector2 v_front_bot = {z_min, y_bot};
    Vector2 v_back_bot = {z_max, y_bot};
    Vector2 v_back_top = {z_max, y_top};
    Vector2 p_zy = {point.z, point.y};

    Vector2 c1 = closest_point_seg_2d(v_front_bot, v_back_bot, p_zy); // Floor
    Vector2 c2 = closest_point_seg_2d(v_back_bot, v_back_top, p_zy);  // Back
    Vector2 c3 = closest_point_seg_2d(v_front_bot, v_back_top, p_zy); // Slope

    fp6_pro_t d1_x = (fp6_pro_t)p_zy.x - c1.x;
    fp6_pro_t d1_y = (fp6_pro_t)p_zy.y - c1.y;
    fp6_pro_t d1 = d1_x * d1_x + d1_y * d1_y;

    fp6_pro_t d2_x = (fp6_pro_t)p_zy.x - c2.x;
    fp6_pro_t d2_y = (fp6_pro_t)p_zy.y - c2.y;
    fp6_pro_t d2 = d2_x * d2_x + d2_y * d2_y;

    fp6_pro_t d3_x = (fp6_pro_t)p_zy.x - c3.x;
    fp6_pro_t d3_y = (fp6_pro_t)p_zy.y - c3.y;
    fp6_pro_t d3 = d3_x * d3_x + d3_y * d3_y;

    Vector2 best = c1;
    fp6_pro_t best_d = d1;
    if (d2 < best_d) {
        best = c2;
        best_d = d2;
    }
    if (d3 < best_d) {
        best = c3;
    }

    out.z = best.x;
    out.y = best.y;
    return out;
}

// outer stuff

Vector3 collision_closest_point(const Collider *col, Vector3 pos, angle_t roll,
                                Vector3 pt) {
    switch (col->type) {
    case SPHERE:
        return closest_point_on_sphere(pos, col->shape.sphere.radius, pt);
    case RECTANGLE: {
        Vector3 local_pt = world_to_local_xy(pos, roll, pt);
        Vector3 local_closest = closest_point_on_rectangle(
            pos, col->shape.rectangle.half_w, col->shape.rectangle.half_h,
            col->shape.rectangle.half_d, local_pt);
        return local_to_world_xy(pos, roll, local_closest);
    }
    case DIAMOND: {
        Vector3 local_pt = world_to_local_xy(pos, roll, pt);
        Vector3 local_closest = closest_point_on_diamond(
            pos, col->shape.diamond.half_w, col->shape.diamond.half_h,
            col->shape.diamond.half_d, local_pt);
        return local_to_world_xy(pos, roll, local_closest);
    }
    case RAMP:
        return closest_point_on_ramp(pos, col->shape.ramp.half_w,
                                     col->shape.ramp.height,
                                     col->shape.ramp.length, pt);
    default:
        return pt; // Default to returning the point itself for unsupported
                   // collider types
    }
}

bool collision_point_in_collider(const Collider *col, Vector3 pos, angle_t roll,
                                 Vector3 pt) {
    switch (col->type) {
    case SPHERE:
        return point_in_sphere(pos, col->shape.sphere.radius, pt);
    case RECTANGLE: {
        Vector3 local_pt = world_to_local_xy(pos, roll, pt);
        return point_in_rectangle(pos, col->shape.rectangle.half_w,
                                  col->shape.rectangle.half_h,
                                  col->shape.rectangle.half_d, local_pt);
    }
    case DIAMOND: {
        Vector3 local_pt = world_to_local_xy(pos, roll, pt);
        return point_in_diamond(pos, col->shape.diamond.half_w,
                                col->shape.diamond.half_h,
                                col->shape.diamond.half_d, local_pt);
    }
    case RAMP:
        return point_in_ramp(pos, col->shape.ramp.half_w,
                             col->shape.ramp.height, col->shape.ramp.length,
                             pt);
    default:
        return false; // Default to false for unsupported collider types
    }
}

ContactInfo collision_check(const Collider *a, Vector3 pos_a, angle_t roll_a,
                            const Collider *b, Vector3 pos_b, angle_t roll_b) {
    ContactInfo res = (ContactInfo){.hit = false,
                                    .delta = (Vector3){.x = 0, .y = 0, .z = 0},
                                    .unknown_delta = false};

    // check with closest point
    Vector3 skin_a = collision_closest_point(a, pos_a, roll_a, pos_b);
    Vector3 pB = collision_closest_point(b, pos_b, roll_b, skin_a);
    Vector3 pA = collision_closest_point(a, pos_a, roll_a, pB);

    if (!collision_point_in_collider(b, pos_b, roll_b, pA)) {
        return res;
    }
    res.hit = true;

    // HAHAHAHA! IF ORIGINS ARENT INSIDE SOLID (SHOULDNT UNLESS FAST MOVING
    // OBJECTS) THEN I CAN USE THEM TO GET DELTA  :))))
    Vector3 skin_b = collision_closest_point(b, pos_b, roll_b, pos_a);

    if (a->type == SPHERE) {
        // Exact analytical push-out for a sphere from the closest surface point
        // on B
        Vector3 diff = vec3_subtract(pos_a, skin_b);
        fp6_pro_t dist_sq = vec3_dist_sq(diff);
        fp6_t r = a->shape.sphere.radius;

        if (dist_sq == 0) {
            res.unknown_delta = true;
            return res;
        }

        fp6_t dist = fp6_sqrt_pro(dist_sq);
        fp6_t pen = (fp6_t)(r - dist);
        DemoteVector3 push = vec3_div_pro(vec3_scale_pro(diff, pen), dist);
        res.delta = push.res;
    } else {
        res.delta = vec3_subtract(skin_b, skin_a);

        // check if Rect vs Rect to move to smallest side if corner collision
        if (a->type == RECTANGLE && b->type == RECTANGLE && roll_a == 0 &&
            roll_b == 0) {
            Vector3 delta_abs = vec3_abs(res.delta);
            if (delta_abs.x <= delta_abs.y && delta_abs.x <= delta_abs.z) {
                res.delta.y = 0;
                res.delta.z = 0;
            } else if (delta_abs.y <= delta_abs.x &&
                       delta_abs.y <= delta_abs.z) {
                res.delta.x = 0;
                res.delta.z = 0;
            } else {
                res.delta.x = 0;
                res.delta.y = 0;
            }
        }
    }

    if (vec3_is_zero(res.delta)) {
        res.unknown_delta = true;
    }
    return res;
}
