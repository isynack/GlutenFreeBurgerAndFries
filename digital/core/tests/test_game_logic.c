#include "demo_course.h"
#include <assert.h>
#include <stdio.h>

static GameState g;
static PlayerRef player;

static void reset(void) {
    game_reset(&g);
    bool ok = demo_start(&player);
    assert(ok);
    physics_set_scroll_speed(g.progress.speed);
}

static GameCue advance(int16_t steering) {
    bool ok = demo_prepare(player, steering);
    assert(ok);
    tick_physics();
    return game_after_physics(&g, player, PX_TO_FP(16));
}

static ObjectRef contact(bool hazard) {
    PhysicsObject o = {.object = {.state = GHOST,
        .kind = hazard ? BARRIER : PICKUP,
        .collider = {.type = SPHERE, .shape.sphere = {PX_TO_FP(2)}}},
        .body = {.position = {0, 0, PX_TO_FP(2)}}};
    return physics_spawn_object(&o).ref;
}

int main(void) {
    reset();
    unsigned cues = 0;
    for (unsigned i = 1; i <= 1250; i++) {
        GameCue cue = advance(0);
        if (cue == CUE_COIN) ++cues;
        assert(g.phase == GAME_RUNNING);
        assert((cue == CUE_LEVEL) == (i == 1250));
    }
    assert(g.coins > 0 && g.coins == cues);
    assert(physics_get_scroll_speed() == 72);
    for (unsigned i = 0; i < 100; i++) advance(32);
    assert(g.phase == GAME_FALL && physics_get_scroll_speed() == 0);
    uint32_t final_score = g.coins;
    assert(game_step(&g, 1, true, false) == CUE_NONE && g.coins == final_score);

    reset();
    ObjectRef a = contact(false), b = contact(false);
    g.progress.ticks = LEVEL_TICKS - 1;
    assert(advance(0) == CUE_LEVEL && g.coins == 2);
    assert(!physics_get_object_by_ref(a) && !physics_get_object_by_ref(b));
    cues = 0;
    for (unsigned i = 0; i < 40; i++)
        if (advance(0) == CUE_COIN) ++cues;
    assert(cues == 2 && g.coins == 2);
    for (unsigned i = 0; i < 2; i++) {
        reset();
        contact(i == 0);
        contact(i != 0);
        g.progress.ticks = LEVEL_TICKS - 1;
        assert(advance(0) == CUE_DEATH && g.phase == GAME_BARRIER);
        assert(g.coins == 0 && g.progress.level == 1);
        assert(game_after_physics(&g, player, 0) == CUE_NONE);
    }
    reset();
    for (unsigned i = 0; i < 300; ++i) {
        ObjectRef id = contact(false);
        assert(object_ref_is_valid(id));
        bool removed = physics_despawn_object(id);
        assert(removed);
    }
    g.coins = UINT32_MAX - 1;
    game_step(&g, 3, false, false);
    assert(g.coins == UINT32_MAX);
    reset();
    assert(g.coins == 0 && g.phase == GAME_RUNNING && g.progress.level == 1);
    puts("game logic and physics passed");
}
