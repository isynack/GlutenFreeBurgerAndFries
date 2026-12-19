#include "autoplay.h"
#include <stddef.h>
#include "demo_course.h"

/* Raw steering that moves the ball by the wanted sideways distance this tick: main.c scales
 * it by speed / 32, and a stick is analog. */
static int16_t steer_to(const PhysicsObject *b, int target) {
    int speed = physics_get_scroll_speed();
    int d = (target - b->body.position.x) * 32 / (speed > 0 ? speed : 64);
    return (int16_t)(d > 27 ? 27 : d < -27 ? -27 : d);
}

/* Aim for the ramp lane of the platform the ball is over or flying toward. A pad's lane is
 * ramp_base.x. Once the ball is past a pad's ramp that pad is behind it, so the next lane is the target. */
int16_t autoplay_steer(int mode, const PhysicsObject *b) {
    CoursePad cp[4];
    uint8_t n = demo_course_pads(cp, 4, -PX_TO_FP(60));
    int cur = -1;
    for (int i = 0; i < n; i++)
        if (cp[i].center.z + cp[i].half_d > 0) { cur = i; break; }
    if (cur < 0 || mode == AUTOPLAY_NEVER_STEER) return 0;
    int lane = cp[cur].ramp_base.x;
    if (mode == AUTOPLAY_RECKLESS) {
        /* chase the nearest spike ahead */
        const PhysicsObject *best = NULL;
        for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
            const PhysicsObject *o = physics_get_object_by_idx(i);
            if (o && o->object.kind == BARRIER && o->body.position.z > 0 && (!best || o->body.position.z < best->body.position.z)) best = o;
        }
        return best ? steer_to(b, best->body.position.x) : steer_to(b, lane);
    }
    if (mode == AUTOPLAY_GOOD) return steer_to(b, lane);
    int next = cur + 1 < n ? cp[cur + 1].ramp_base.x : lane;
    int away = next > lane ? -1 : 1;                 /* 4 px off the lane centre, away from the next lane */
    return steer_to(b, lane + away * 64 * 4);
}
