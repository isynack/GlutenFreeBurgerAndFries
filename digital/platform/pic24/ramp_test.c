/* Standalone PIC24 course. Build with ramp.mk, leaving the game untouched.
 * The engine rotates XY around Z. Look along +X, with +Y down and Z across
 * the track, so roll is a downhill pitch in this camera's coordinates. */
#include "audio.h"
#include "demo_course.h"
#include "platform.h"
#include "raster.h"

#define P PX_TO_FP
#define SLOPE ((angle_t)2048u) /* 11.25 degrees, exactly 8 sine table steps */
static PlayerRef player;
static ObjectRef floor_ref[2];
static GameState state;
static uint16_t last_ms, buttons, accumulator;
static Vector3 eye;

static Vector3 local(Vector3 pos, angle_t angle, int x, int y, int z) {
    return vec3_add(pos, vec3_rotate_z((Vector3){P(x), P(y), P(z)}, angle));
}

static bool deck(unsigned i, Vector3 start, angle_t angle) {
    /* Start is the near edge on the top face. Both decks are 80 x 48 x 6. */
    PhysicsObject ground = {
        .object = {.state = ACTIVE,
                   .kind = TERRAIN,
                   .collider = {.type = RECTANGLE,
                                .shape.rectangle = {P(40), P(3), P(24)}}},
        .body = {.position = local(start, angle, 40, 3, 0), .roll = angle}};
    floor_ref[i] = physics_spawn_object(&ground).ref;
    if (!object_ref_is_valid(floor_ref[i]))
        return false;
    /* A repeatable center trail and opposite-side hazards on the two decks. */
    for (int k = 0; k < 4; k++) {
        int x = k == 3 ? 8 : -20 + k * 22;
        int z = k == 3 ? (i ? 13 : -13) : 0;
        PhysicsObject item = {
            .object = {.state = GHOST,
                       .kind = k == 3 ? BARRIER : PICKUP,
                       .collider = {.type = SPHERE, .shape.sphere = {P(3)}}},
            .body = {.parented = {.parent = floor_ref[i],
                                  .local_offset = {P(x), P(-6), P(z)}},
                     .position = local(ground.body.position, angle, x, -6, z),
                     .roll = angle}};
        if (!object_ref_is_valid(physics_spawn_object(&item).ref))
            return false;
    }
    return true;
}

static void restart(void) {
    accumulator = 0;
    game_reset(&state);
    physics_init();
    physics_set_scroll_speed(0);
    PhysicsObject ball = {
        .object = {.state = ACTIVE,
                   .collider = {.type = SPHERE, .shape.sphere = {P(3)}}},
        .body = {.gravity_enabled = true}};
    player = physics_spawn_player(&ball).ref;
    if (!player_ref_is_valid(player) ||
        !deck(0, (Vector3){P(-8), P(3), 0}, 0) ||
        !deck(1, (Vector3){P(72), P(3), 0}, SLOPE))
        state.phase = GAME_ERROR;
}

static void advance(int16_t stick) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    int16_t steer = stick < 448   ? (448 - stick) / 16
                    : stick > 576 ? (576 - stick) / 16
                                  : 0;
    /* Move the player instead of scrolling along the engine's Z axis. */
    Vector3 velocity = {32, ball->body.velocity.y, steer};
    /* The generic closest-point solver can miss the long face near an
     * end. Limit the next step against each deck in its local frame.
     * Outside the footprint gravity takes over again. */
    Vector3 next = vec3_add(ball->body.position, velocity);
    next.y += GRAVITY;
    for (unsigned i = 0; i < 2; i++) {
        const RigidBody *g = &physics_get_object_by_ref(floor_ref[i])->body;
        Vector3 q =
            vec3_rotate_z(vec3_subtract(next, g->position), (angle_t)-g->roll);
        if (q.x < P(-40) || q.x > P(40) || q.z < P(-24) || q.z > P(24))
            continue;
        if (q.y > P(-6) && q.y < P(-3)) {
            velocity.y -= (q.y + P(6));
            break;
        }
    }
    physics_apply_player_input(player, velocity);
    tick_physics();
    GameCue cue = game_after_physics(&state, player, P(32));
    physics_set_scroll_speed(0);
    if (cue != CUE_NONE)
        platform_play_cue(cue);
    if (cue == CUE_DEATH)
        platform_music(false);
}

/* Depth-tested perspective projection onto the PIC's scanline rasterizer. */
typedef struct {
    int16_t x, y;
    uint16_t d;
} Point;
static Point project(Vector3 v) {
    int d = v.x - eye.x;
    if (d < P(18))
        d = P(18);
    return (Point){(int16_t)(80 + 108L * v.z / d),
                   (int16_t)(12 + 108L * (v.y - eye.y) / d), (uint16_t)d};
}
static void tri(Point a, Point b, Point c, uint16_t color) {
    RasterTri t = {{a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.d, b.d, c.d}, color};
    raster_add(&t);
}
static void surface(const PhysicsObject *o) {
    Vector3 pos = o->body.position;
    angle_t r = o->body.roll;
    Point l = {0}, h = {0};
    for (int j = 0; j <= 8; j++) {
        Vector3 edge = local(pos, r, j * 10 - 40, -3, -24);
        Point a = project(edge);
        edge.z = P(24);
        Point b = project(edge);
        if (j && edge.x - eye.x > P(18)) {
            uint16_t color = r ? 0x04D3 : 0x31EB;
            if (j & 1)
                color += 0x0841;
            tri(l, h, a, color);
            tri(h, b, a, color);
        }
        l = a;
        h = b;
    }
}
static void marker(const PhysicsObject *o, bool ball) {
    Vector3 v = o->body.position;
    if (v.x - eye.x < P(18))
        return;
    Point p = project(v);
    int radius = (int)(108L * P(3) / p.d);
    Point a = p, b = p, c = p, d = p;
    a.x -= radius;
    b.y -= radius;
    c.x += radius;
    d.y += radius;
    if (!ball && o->object.kind == BARRIER) {
        a.y -= radius;
        b.x += radius;
        c.y += radius;
        d.x -= radius;
        tri(a, b, c, 0xFA09);
        tri(a, c, d, 0xC802);
    } else {
        tri(a, b, c, ball ? 0xBFFF : 0xFFCA);
        tri(a, c, d, ball ? 0x349F : 0xFD40);
    }
}
static void sky(uint8_t y, uint16_t *line) {
    for (unsigned x = 0; x < SCREEN_WIDTH; x++)
        line[x] = y < 32 ? 0x212D : 0x1085;
}
static void hud(uint8_t y, uint16_t *line) {
    demo_overlay_row(&state, y, line);
    if (state.phase == GAME_BARRIER || state.phase == GAME_FALL)
        demo_game_over_row(y, line);
}
static void draw(void) {
    const PhysicsObject *ball = physics_get_player_by_ref(player);
    if (!ball)
        return;
    eye = vec3_add(ball->body.position, (Vector3){P(-48), P(-36), 0});
    platform_frame_begin();
    raster_begin();
    for (uint8_t i = 0; i < MAX_OBJECTS; i++) {
        const PhysicsObject *o = physics_get_object_by_idx(i);
        if (!o)
            continue;
        if (o->object.kind == TERRAIN)
            surface(o);
        else
            marker(o, false);
    }
    marker(ball, true);
    raster_end(sky, hud);
    platform_frame_end();
}
void init_core(void) {
    restart();
    last_ms = platform_get_ticks();
    buttons = 0;
}
uint8_t core_frame(void) {
    PlatformInput in;
    platform_get_input(&in);
    uint16_t now = platform_get_ticks(), elapsed = (uint16_t)(now - last_ms);
    last_ms = now;
    uint16_t pressed = (uint16_t)(in.buttons & ~buttons);
    buttons = in.buttons;
    if ((pressed & BTN_USE) && state.phase != GAME_RUNNING &&
        state.phase != GAME_PAUSED) {
        restart();
        platform_music(true);
    } else if ((pressed & BTN_PAUSE) &&
               (state.phase == GAME_RUNNING || state.phase == GAME_PAUSED)) {
        state.phase = state.phase == GAME_RUNNING ? GAME_PAUSED : GAME_RUNNING;
        platform_music_pause(state.phase == GAME_PAUSED);
    } else if (state.phase == GAME_RUNNING) {
        accumulator += (elapsed > 200u ? 200u : elapsed);
        while (accumulator >= LEVEL_TICK_MS && state.phase == GAME_RUNNING) {
            accumulator -= LEVEL_TICK_MS;
            advance((int16_t)in.l_stick_x);
        }
    }
    draw();
    return 1;
}
