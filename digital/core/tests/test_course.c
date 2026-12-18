#include "demo_course.h"
#include <assert.h>
#include <stdio.h>

/*
 * The course has to be survivable by construction: whatever the generator
 * makes, a ball steered at the joystick's real top speed can get from each
 * platform to the next. This plays whole runs through every level, with
 * policies that are good and policies that are as unhelpful as allowed.
 */

#define STEER 27 /* slowest full-stick steering in main.c */

typedef enum { GOOD, WORST_EDGE, NEVER_STEER } Policy;

static GameState g;
static PlayerRef player;

static int16_t clamp_steer(int target, int x) {
    int d = target - x;
    return d > STEER ? STEER : d < -STEER ? -STEER : (int16_t)d;
}

/* Index of the platform the ball is over or about to be over */
static int current_pad(const CoursePad *pads, uint8_t n) {
    for (int i = 0; i < n; ++i)
        if (pads[i].center.z + pads[i].half_d > 0)
            return i;
    return -1;
}

static int16_t steer(Policy policy) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    CoursePad pads[4];
    uint8_t n = demo_course_pads(pads, 4, -PX_TO_FP(60));
    int cur = current_pad(pads, n);
    if (policy == NEVER_STEER || cur < 0)
        return 0;
    int here = pads[cur].ramp_base.x;
    int there = cur + 1 < n ? pads[cur + 1].ramp_base.x : here;
    int ramp_start = pads[cur].ramp_base.z - pads[cur].ramp_half_d;
    if (ball->body.position.z >= ramp_start)
        return clamp_steer(there, ball->body.position.x); /* take off for the next one */
    if (policy == GOOD)
        return clamp_steer(here, ball->body.position.x);
    /* Sit on the edge farthest from the next platform until the last moment */
    int away = there > here ? -1 : 1;
    return clamp_steer(here + away * PX_TO_FP(10), ball->body.position.x);
}

static bool tick(Policy policy) {
    if (!demo_prepare(player, steer(policy)))
        return false;
    tick_physics();
    game_after_physics_with_events(&g, player, PX_TO_FP(16), false, demo_crashed(player));
    return g.phase == GAME_RUNNING;
}

static void start(uint16_t seed) {
    game_reset(&g);
    demo_course_seed(seed);
    bool ok = demo_start(&player);
    assert(ok);
    physics_set_scroll_speed(g.progress.speed);
}

/* Pads are on a hill, rolled, and have gaps between them */
static void test_layout(void) {
    unsigned rolled = 0, checked = 0;
    for (uint16_t seed = 1; seed <= 20; ++seed) {
        start(seed);
        for (unsigned t = 0; t < 4000; ++t) {
            bool alive = tick(GOOD);
            assert(alive);
            CoursePad p[4];
            uint8_t n = demo_course_pads(p, 4, -PX_TO_FP(500));
            for (uint8_t i = 0; i < n; ++i) {
                /* Within 10 degrees of level */
                int16_t roll = (int16_t)p[i].roll;
                assert(roll > -DEG_TO_ANGLE(9) && roll < DEG_TO_ANGLE(9));
                rolled += roll != 0;
                /* The top surface at the middle of the pad is on the hill: 3 px
                 * at the ball, dropping 1 px per 16 px of distance */
                int plane = PX_TO_FP(3) + p[i].center.z / 16;
                int top = p[i].ramp_base.y;
                int off = plane - top;
                assert(off >= -PX_TO_FP(1) && off <= PX_TO_FP(1));
                if (i + 1 < n) {
                    /* A gap you can see: at least 8 px */
                    int end = p[i].center.z + p[i].half_d;
                    int next = p[i + 1].center.z - p[i + 1].half_d;
                    assert(next - end >= PX_TO_FP(8));
                }
                ++checked;
            }
        }
    }
    assert(checked > 1000 && rolled * 2 > checked);
}

/* Steering is needed, the ball really leaves the ramp, and the ball
 * stays near the hill's height instead of drifting off. */
static void test_ramps_and_hill(void) {
    unsigned launched = 0;
    for (uint16_t seed = 1; seed <= 10; ++seed) {
        start(seed);
        int16_t lowest = 0, highest = 0;
        bool was_on_ramp = false;
        int ramp_top = 0;
        for (unsigned t = 0; t < 3000; ++t) {
            bool alive = tick(GOOD);
            assert(alive);
            const PhysicsObject *b = physics_get_player_by_ref(player);
            if (b->body.position.y < lowest)
                lowest = b->body.position.y;
            if (b->body.position.y > highest)
                highest = b->body.position.y;
            CoursePad p[4];
            uint8_t n = demo_course_pads(p, 4, -PX_TO_FP(60));
            int cur = current_pad(p, n);
            bool on_ramp = cur >= 0 && b->body.position.z >= p[cur].ramp_base.z - p[cur].ramp_half_d;
            if (on_ramp)
                ramp_top = p[cur].ramp_base.y - p[cur].ramp_h;
            if (was_on_ramp && !on_ramp) {
                /* Past the end of the ramp the ball is above where its top was */
                assert(b->body.position.y < ramp_top);
                ++launched;
            }
            was_on_ramp = on_ramp;
        }
        assert(lowest > -PX_TO_FP(40) && highest < PX_TO_FP(12));
    }
    assert(launched > 50);
}

static unsigned run(Policy policy, unsigned seeds, unsigned levels, unsigned *fallbacks) {
    unsigned deaths = 0;
    *fallbacks = 0;
    for (uint16_t seed = 1; seed <= seeds; ++seed) {
        start((uint16_t)(seed * 40503u));
        for (unsigned t = 0; t < levels * LEVEL_TICKS; ++t) {
            if (!tick(policy)) {
                ++deaths;
                break;
            }
        }
        *fallbacks += demo_course_fallbacks();
    }
    return deaths;
}

int main(void) {
    test_layout();
    test_ramps_and_hill();

    unsigned fallbacks;
    /* Every speed the game reaches, with the level changes that come with it */
    assert(run(GOOD, 24, 18, &fallbacks) == 0 && fallbacks == 0);
    assert(run(WORST_EDGE, 24, 18, &fallbacks) == 0 && fallbacks == 0);
    /* And the course does need steering, or the above would prove nothing */
    assert(run(NEVER_STEER, 10, 3, &fallbacks) == 10);
    puts("course passed");
}
