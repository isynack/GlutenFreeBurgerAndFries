#include "demo_course.h"
#include <assert.h>
#include <stdio.h>

/*
 * The course has to be survivable by construction: whatever the generator
 * makes, a ball steered at the joystick's real top speed can get from each
 * platform to the next. This plays whole runs through every level, with
 * policies that are good and policies that are as unhelpful as allowed, and
 * checks what makes the course what it is: two platform sizes, ramp lanes,
 * rotation, tunnels and moving spikes.
 */

#define STEER 27 /* slowest full-stick steering in main.c */
#define FULL_W PX_TO_FP(24)
#define THIRD_W PX_TO_FP(8)

typedef enum { GOOD, WORST_EDGE, NEVER_STEER, RECKLESS, WALL_PUSH } Policy;

static GameState g;
static PlayerRef player;

/* Raw steering that moves the ball by the wanted sideways distance this tick. main.c scales
 * steering by speed / 32, and a stick is analog. */
static int16_t clamp_steer(int target, int x) {
    int speed = physics_get_scroll_speed();
    int d = (target - x) * 32 / (speed > 0 ? speed : 64);
    return d > STEER ? STEER : d < -STEER ? -STEER : (int16_t)d;
}

/* Index of the platform the ball is over or flying toward */
static int current_pad(const CoursePad *pads, uint8_t n) {
    for (int i = 0; i < n; ++i)
        if (pads[i].center.z + pads[i].half_d > 0)
            return i;
    return -1;
}

static const PhysicsObject *nearest_spike(void) {
    const PhysicsObject *best = NULL;
    for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
        const PhysicsObject *o = physics_get_object_by_idx(i);
        if (o && o->object.kind == BARRIER && o->body.position.z > 0 &&
            (!best || o->body.position.z < best->body.position.z))
            best = o;
    }
    return best;
}

/* Aim for the ramp lane of the platform the ball is over or flying toward. A
 * ball that lands in a lane is clear of the spikes, which patrol the others. */
static int16_t steer(Policy policy) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    CoursePad pads[4];
    uint8_t n = demo_course_pads(pads, 4, -PX_TO_FP(60));
    int cur = current_pad(pads, n);
    if (policy == NEVER_STEER || cur < 0)
        return 0;
    int lane = pads[cur].ramp_base.x;
    int x = ball->body.position.x;
    switch (policy) {
    case RECKLESS: {
        const PhysicsObject *s = nearest_spike();
        return clamp_steer(s ? s->body.position.x : lane, x);
    }
    case WALL_PUSH:
        /* Lean on the wall as hard as possible inside a tunnel */
        return demo_course_in_tunnel() ? STEER : clamp_steer(lane, x);
    case WORST_EDGE: {
        /* Sit 4 px off the lane's centre, away from the next lane */
        int next = cur + 1 < n ? pads[cur + 1].ramp_base.x : lane;
        return clamp_steer(lane + (next > lane ? -1 : 1) * PX_TO_FP(4), x);
    }
    default:
        return clamp_steer(lane, x);
    }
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

/* Sizes, lanes, rotation, tunnels, spikes: what's on the course */
static void test_layout(void) {
    unsigned full = 0, third = 0, rolled = 0, checked = 0;
    unsigned lanes[3] = {0, 0, 0}, rotated = 0, tunnels = 0, in_tunnel = 0, spikes_seen = 0;
    unsigned spike_moved = 0;
    unsigned long shift_sum = 0, shift_n = 0, big_ramps = 0;
    for (uint16_t seed = 1; seed <= 20; ++seed) {
        start(seed);
        CoursePad last[4];
        uint8_t nlast = 0;
        int16_t spike_x[MAX_OBJECTS] = {0};
        for (unsigned t = 0; t < 4000; ++t) {
            bool alive = tick(GOOD);
            assert(alive);
            CoursePad p[4];
            uint8_t n = demo_course_pads(p, 4, -PX_TO_FP(500));
            for (uint8_t i = 0; i < n; ++i) {
                /* Within 17 degrees of level: 16 of them from rotation */
                int16_t roll = (int16_t)p[i].roll;
                assert(roll > -DEG_TO_ANGLE(17) && roll < DEG_TO_ANGLE(17));
                rolled += roll != 0;
                /* Full or one third size: three lanes, or one */
                assert(p[i].half_w == FULL_W || p[i].half_w == THIRD_W);
                full += p[i].half_w == FULL_W;
                third += p[i].half_w == THIRD_W;
                /* The ramp is in a lane: its centre is -16, 0 or 16 from the pad's. A
                 * third-size pad is the lane. */
                int off = (p[i].ramp_base.x - p[i].center.x) / FP_SCALE;
                if (p[i].half_w == THIRD_W)
                    assert(off >= -2 && off <= 2);
                /* the slab hangs below the top by up to 8 px, shifted sideways by the roll */
                lanes[off < -8 ? 0 : off > 8 ? 2 : 1] += p[i].half_w == FULL_W;
                /* The top surface at the middle of the pad is on the hill: 3 px at the
                 * ball, dropping 1 px per 8 px of distance. Checked where the lane is the
                 * centre line. */
                if (p[i].half_w == THIRD_W) {
                    int off = PX_TO_FP(3) + p[i].center.z / 8 - p[i].ramp_base.y;
                    assert(off >= -PX_TO_FP(1) && off <= PX_TO_FP(1));
                }
                if (i + 1 < n) {
                    /* A gap you can see: at least 8 px */
                    int end = p[i].center.z + p[i].half_d;
                    int next = p[i + 1].center.z - p[i + 1].half_d;
                    assert(next - end >= PX_TO_FP(8));
                }
                tunnels += p[i].tunnel;
                big_ramps += p[i].ramp_h > PX_TO_FP(12);
                if (i + 1 < n) {
                    int dl = (p[i + 1].ramp_base.x - p[i].ramp_base.x) / FP_SCALE;
                    shift_sum += (unsigned long)(dl < 0 ? -dl : dl);
                    ++shift_n;
                }
                if (p[i].tunnel)
                    assert(p[i].half_w == THIRD_W); /* only on small platforms */
                /* a platform that turned since last tick */
                for (uint8_t j = 0; j < nlast; ++j)
                    if (last[j].center.z - p[i].center.z > 0 && last[j].center.z - p[i].center.z < 400 &&
                        last[j].half_w == p[i].half_w && last[j].roll != p[i].roll &&
                        last[j].half_d == p[i].half_d)
                        ++rotated;
                ++checked;
            }
            for (uint8_t i = 0; i < n; ++i)
                last[i] = p[i];
            nlast = n;
            in_tunnel += demo_course_in_tunnel();
            /* spikes: only on full pads, never in the ramp lane, and they move */
            for (uint8_t k = 0; k < MAX_OBJECTS; ++k) {
                const PhysicsObject *o = physics_get_object_by_idx(k);
                if (!o || o->object.kind != BARRIER)
                    continue;
                ++spikes_seen;
                for (uint8_t i = 0; i < n; ++i) {
                    if (o->body.position.z < p[i].center.z - p[i].half_d ||
                        o->body.position.z > p[i].center.z + p[i].half_d)
                        continue;
                    assert(p[i].half_w == FULL_W);
                    int clear = o->body.position.x - p[i].ramp_base.x;
                    clear = clear < 0 ? -clear : clear;
                    assert(clear >= PX_TO_FP(10)); /* 16 less the 3 it swings, less the 1.4 the tilt takes */
                }
                if (spike_x[k] && spike_x[k] != o->body.position.x)
                    ++spike_moved;
                spike_x[k] = o->body.position.x;
            }
        }
    }
    assert(checked > 1000 && rolled * 2 > checked);
    assert(full > 500 && third > 300);
    assert(lanes[0] > 100 && lanes[1] > 100 && lanes[2] > 100);
    assert(rotated > 200 && tunnels > 50 && in_tunnel > 100);
    assert(spikes_seen > 1000 && spike_moved * 2 > spikes_seen);
    /* The next ramp is a long way from this one, so the ball has to cross the platform,
     * and some ramps are taller than the usual for a long jump */
    assert(shift_sum / shift_n >= 10);
    assert(big_ramps * 10 > shift_n);
}

/* The ball really leaves the ramp, and stays near the hill's height instead of drifting off. */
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
                /* Past the end of the ramp the ball is above where its top was, give or take the tilt */
                assert(b->body.position.y < ramp_top + PX_TO_FP(4));
                ++launched;
            }
            was_on_ramp = on_ramp;
        }
        assert(lowest > -PX_TO_FP(60) && highest < PX_TO_FP(15));
    }
    assert(launched > 50);
}

/* The three kinds of block: sliders swing across their lane, bobbers rise out of the
 * surface and sink back into it, static ones don't move. Each is in a lane the ramp isn't. */
static void test_block_kinds(void) {
    unsigned seen[3] = {0, 0, 0};
    int16_t xmin[3] = {32767, 32767, 32767}, xmax[3] = {-32768, -32768, -32768};
    int16_t ymin[3] = {32767, 32767, 32767}, ymax[3] = {-32768, -32768, -32768};
    for (uint16_t seed = 1; seed <= 20; ++seed) {
        start(seed);
        for (unsigned t = 0; t < 4000; ++t) {
            bool alive = tick(GOOD);
            assert(alive);
            for (uint8_t k = 0; k < MAX_OBJECTS; ++k) {
                const PhysicsObject *o = physics_get_object_by_idx(k);
                if (!o || o->object.kind != BARRIER)
                    continue;
                unsigned kind = (unsigned)o->body.parented.local_roll;
                assert(kind <= BLOCK_STATIC);
                ++seen[kind];
                /* only the sliding blocks' x moves, relative to the pad, and only the bobbers' y */
                int16_t lx = o->body.parented.local_offset.x, ly = o->body.parented.local_offset.y;
                xmin[kind] = lx < xmin[kind] ? lx : xmin[kind];
                xmax[kind] = lx > xmax[kind] ? lx : xmax[kind];
                ymin[kind] = ly < ymin[kind] ? ly : ymin[kind];
                ymax[kind] = ly > ymax[kind] ? ly : ymax[kind];
            }
        }
    }
    for (unsigned k = 0; k < 3; ++k)
        assert(seen[k] > 500);
    /* Height in the pad's frame tells the kinds apart: sliders and static blocks stay on the surface */
    assert(ymin[BLOCK_BOB] <= -PX_TO_FP(5) && ymax[BLOCK_BOB] >= PX_TO_FP(3)); /* out of the surface, and sunk */
    assert(ymin[BLOCK_SLIDE] == -PX_TO_FP(3) && ymax[BLOCK_SLIDE] == -PX_TO_FP(3)); /* sliders stay on it */
    assert(ymin[BLOCK_STATIC] == -PX_TO_FP(3) && ymax[BLOCK_STATIC] == -PX_TO_FP(3));
}

/* The walls of a tunnel kill: leaning on one all the way is death, in every tunnel, and holding the lane is not */
static void test_tunnel_walls(void) {
    unsigned in_tunnel_deaths = 0, runs_with_tunnel = 0;
    for (uint16_t seed = 1; seed <= 30; ++seed) {
        start(seed);
        bool seen = false;
        for (unsigned t = 0; t < 4000; ++t) {
            seen |= demo_course_in_tunnel();
            if (!tick(WALL_PUSH)) {
                in_tunnel_deaths += demo_course_in_tunnel();
                break;
            }
        }
        runs_with_tunnel += seen;
    }
    assert(runs_with_tunnel >= 25 && in_tunnel_deaths >= 25);
}

/* Coins and blocks are children of their platform: wherever it is and however it turns they
 * stay the same distance above its surface (a coin 4 px, a block's centre 3 px), and the air coins
 * after a jump are there, and bigger */
static void test_children(void) {
    unsigned checked = 0, air = 0, rotating = 0;
    for (uint16_t seed = 1; seed <= 12; ++seed) {
        start(seed);
        for (unsigned t = 0; t < 4000; ++t) {
            bool alive = tick(GOOD);
            assert(alive);
            CoursePad p[6];
            uint8_t n = demo_course_pads(p, 6, -PX_TO_FP(500));
            for (uint8_t k = 0; k < MAX_OBJECTS; ++k) {
                const PhysicsObject *o = physics_get_object_by_idx(k);
                if (!o || (o->object.kind != PICKUP && o->object.kind != BARRIER))
                    continue;
                if (o->object.collider.shape.sphere.radius > PX_TO_FP(3)) {
                    ++air;
                    continue;
                }
                for (uint8_t i = 0; i < n; ++i) {
                    if (o->body.position.z < p[i].center.z - p[i].half_d ||
                        o->body.position.z > p[i].ramp_base.z - p[i].ramp_half_d)
                        continue; /* over the flat part */
                    /* surface height at the object's x, from the lane's point on it and the roll */
                    int32_t tan = ((int32_t)fp_sin(p[i].roll) * 16384) / fp_cos(p[i].roll);
                    int32_t surf = p[i].ramp_base.y + (int32_t)(o->body.position.x - p[i].ramp_base.x) * tan / 16384;
                    int32_t above = surf - o->body.position.y; /* fp, above the surface */
                    if (o->object.kind == PICKUP)
                        assert(above >= PX_TO_FP(3) && above <= PX_TO_FP(5) + 16);
                    else if (o->body.parented.local_roll == BLOCK_BOB)
                        assert(above >= -PX_TO_FP(5) && above <= PX_TO_FP(7)); /* sunk, up to 9 px out */
                    else
                        assert(above >= PX_TO_FP(2) && above <= PX_TO_FP(4));
                    rotating += (int16_t)p[i].roll > DEG_TO_ANGLE(9) || (int16_t)p[i].roll < -DEG_TO_ANGLE(9);
                    ++checked;
                }
            }
        }
    }
    assert(checked > 3000 && rotating > 300 && air > 1000);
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
    test_tunnel_walls();
    test_children();
    test_block_kinds();

    unsigned fallbacks;
    /* Every speed the game reaches, with the level changes that come with it */
    assert(run(GOOD, 24, 18, &fallbacks) == 0 && fallbacks == 0);
    assert(run(WORST_EDGE, 24, 18, &fallbacks) == 0 && fallbacks == 0);
    /* And the course does need steering, and the spikes do kill, or the above would prove nothing */
    assert(run(NEVER_STEER, 10, 3, &fallbacks) == 10);
    assert(run(RECKLESS, 10, 3, &fallbacks) == 10);
    puts("course passed");
}
