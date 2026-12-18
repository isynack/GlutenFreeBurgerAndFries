#include "demo_course.h"
#include <assert.h>
#include <stdio.h>

static PlayerRef player;

static const PhysicsObject *advance(int16_t steering) {
    assert(demo_prepare(player, steering));
    tick_physics();
    assert(demo_finish(player));
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    assert(ball != NULL);
    return ball;
}

static void reset(int16_t speed) {
    assert(demo_start_terrain(&player));
    physics_set_scroll_speed(speed);
}

static void test_layout(void) {
    TerrainSlice s = terrain_slice(0, TERRAIN_RAMP_START);
    assert(s.kind == COURSE_RAMP && s.rise == 0);
    s = terrain_slice(0, TERRAIN_RAMP_START + TERRAIN_RAMP_LENGTH / 2);
    assert(s.kind == COURSE_RAMP && s.rise == TERRAIN_RAMP_RISE / 2);
    s = terrain_slice(0, TERRAIN_RAMP_END);
    assert(!terrain_supports(s, 0) && s.kind == COURSE_GAP);
    s = terrain_slice(0, TERRAIN_GAP_END);
    assert(terrain_supports(s, 0) && s.kind == COURSE_FLAT);
    s = terrain_slice(0, TERRAIN_CUT_START);
    assert(!terrain_supports(s, -PX_TO_FP(14)));
    assert(terrain_supports(s, PX_TO_FP(14)));
    assert(terrain_supports(s, 0));
    s = terrain_slice(32768u, TERRAIN_CUT_START);
    assert(terrain_supports(s, -PX_TO_FP(14)));
    assert(!terrain_supports(s, PX_TO_FP(14)));
    assert(terrain_slice(65530u, 6).kind == COURSE_FLAT);
    assert(terrain_next_ramp(0, -PX_TO_FP(22)) == TERRAIN_RAMP_START);
}

static void test_jump(int16_t speed) {
    reset(speed);
    bool climbed = false, crossed_gap = false, landed = false;
    int32_t traveled = 0;
    /* Two whole cycles, including the alternating side cuts and wrap. */
    while (traveled < 2L * (int32_t)TERRAIN_CYCLE_FP + PX_TO_FP(8)) {
        const PhysicsObject *ball = advance(0);
        traveled += speed;
        TerrainSlice slice = terrain_slice(demo_terrain_phase(), 0);
        fp6_t y = ball->body.position.y;
        if (slice.kind == COURSE_RAMP && y < 0) climbed = true;
        if (slice.kind == COURSE_GAP) {
            assert(y < 0); /* Always above the flat road through the gap. */
            crossed_gap = true;
        }
        if (crossed_gap && slice.kind == COURSE_FLAT && y == 0)
            landed = true;
        assert(y < PX_TO_FP(16));
        assert(ball->body.position.z == 0);
        /* Objects must remain off the jump and cut, even after scrolling. */
        for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
            const PhysicsObject *o = physics_get_object_by_idx(i);
            if (o && o->object.kind != TERRAIN) {
                TerrainSlice at = terrain_slice(demo_terrain_phase(), o->body.position.z);
                assert(at.kind == COURSE_FLAT);
            }
        }
    }
    assert(climbed && crossed_gap && landed);
}

static void test_cut_fall(bool second_cycle) {
    reset(LEVEL_BASE_SPEED);
    int32_t cut = (second_cycle ? (int32_t)TERRAIN_CYCLE_FP : 0) +
                  TERRAIN_CUT_START;
    int32_t traveled = 0;
    while (traveled < cut - PX_TO_FP(40)) {
        advance(0);
        traveled += LEVEL_BASE_SPEED;
    }

    int16_t steering = second_cycle ? 32 : -32;
    for (unsigned i = 0; i < 28; ++i) {
        advance(steering);
        traveled += LEVEL_BASE_SPEED;
    }
    GameState game;
    game_reset(&game);
    bool fell = false;
    for (unsigned i = 0; i < 100; ++i) {
        const PhysicsObject *ball = advance(0);
        if (ball->body.position.y >= PX_TO_FP(16)) {
            assert(game_after_physics(&game, player, PX_TO_FP(16)) == CUE_DEATH);
            assert(game.phase == GAME_FALL);
            fell = true;
            break;
        }
    }
    assert(fell);
}

/* Follow coins using only the player steering interface, including rows
 * generated before a jump and before each alternating missing lane. */
static void test_coin_route(int16_t speed) {
    GameState game;
    game_reset(&game);
    game.progress.speed = speed;
    assert(demo_start_terrain(&player));
    physics_set_scroll_speed(speed);
    for (unsigned tick = 0; tick < 3000u; ++tick) {
        const PhysicsObject *ball = physics_get_player_by_ref(player);
        int target = 0, nearest = INT16_MAX;
        for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
            const PhysicsObject *o = physics_get_object_by_idx(i);
            if (!o || o->object.kind != PICKUP) continue;
            if (o->body.position.z >= 0 && o->body.position.z < nearest) {
                nearest = o->body.position.z;
                target = o->body.position.x;
            }
        }
        int dx = target - ball->body.position.x;
        int16_t steer = dx > 16 ? 30 : dx < -16 ? -30 : 0;
        advance(steer);
        game_after_physics(&game, player, PX_TO_FP(16));
        assert(game.phase == GAME_RUNNING);
    }
    assert(game.coins > 0);
}

static void test_missed_ramp(int16_t speed, int16_t steering) {
    reset(speed);
    while (demo_terrain_phase() < PX_TO_FP(230)) {
        const PhysicsObject *b = advance(demo_terrain_phase() < 24 * speed ? steering : 0);
        if (demo_terrain_phase() < TERRAIN_RAMP_END)
            assert(b->body.position.y == 0);
        else
            assert(b->body.position.y > 0);
        if (b->body.position.y >= PX_TO_FP(16)) return;
    }
    for (int i = 0; i < 30; ++i)
        if (advance(0)->body.position.y >= PX_TO_FP(16)) return;
    assert(0 && "A missed ramp must lead to a fall");
}

static void test_landing_row(int16_t speed) {
    reset(speed);
    for (int lap = 0; lap < 2; ++lap) {
        while ((demo_terrain_phase() & 0x7fffu) < TERRAIN_RAMP_START)
            advance(0);
        unsigned coins = 0, barriers = 0;
        for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
            const PhysicsObject *o = physics_get_object_by_idx(i);
            if (!o) continue;
            int z = (int)(demo_terrain_phase() & 0x7fffu) + o->body.position.z;
            assert(z >= PX_TO_FP(244) && z < PX_TO_FP(321));
            if (o->object.kind == PICKUP) ++coins;
            if (o->object.kind == BARRIER) ++barriers;
        }
        assert(coins >= 2 && barriers >= 1);
        while ((demo_terrain_phase() & 0x7fffu) < PX_TO_FP(340))
            advance(0);
        bool next_group = false;
        for (uint8_t i = 0; i < MAX_OBJECTS; ++i) {
            const PhysicsObject *o = physics_get_object_by_idx(i);
            if (o && o->object.kind == PICKUP) next_group = true;
        }
        assert(next_group);
        while ((demo_terrain_phase() & 0x7fffu) >= PX_TO_FP(340))
            advance(0);
    }
}

int main(void) {
    test_layout();
    for (int16_t speed = LEVEL_BASE_SPEED; speed <= LEVEL_MAX_SPEED;
         speed = (int16_t)(speed + LEVEL_SPEED_STEP))
    {
        test_jump(speed);
        test_missed_ramp(speed, 30);
        test_missed_ramp(speed, -30);
        test_landing_row(speed);
        test_coin_route(speed);
    }
    test_cut_fall(false);
    test_cut_fall(true);
    puts("Terrain layout, all jump speeds, wraparound, coin routes and both side gaps passed!");
    return 0;
}
