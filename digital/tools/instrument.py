"""Copy core/src to a directory and add counters, without touching the real sources.

usage: instrument.py <out_dir> [tris|plan]
  tris  raster.c counts triangles per frame, main.c counts them per model class
  plan  demo_course.c counts jump_window iterations
"""
import glob, os, shutil, sys

out, what = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "tris"
src = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "core", "src")
os.makedirs(out, exist_ok=True)
for f in glob.glob(src + "/*.c"):
    shutil.copy(f, out)

def patch(name, pairs):
    p = os.path.join(out, name)
    s = open(p).read()
    for a, b in pairs:
        assert a in s, (name, a)
        s = s.replace(a, b, 1)
    open(p, "w").write(s)

if what == "tris":
    patch("raster.c", [
        ("static Tri s_tris[RASTER_MAX_TRIS];", "static Tri s_tris[RASTER_MAX_TRIS];\nunsigned g_tri_added, g_tri_attempts;"),
        ("    if (s_count >= RASTER_MAX_TRIS) {\n        s_dropped++;\n        return;\n    }",
         "    g_tri_attempts++;\n    if (s_count >= RASTER_MAX_TRIS) {\n        s_dropped++;\n        return;\n    }\n    g_tri_added++;"),
    ])
    patch("main.c", [
        ("static inline void emit_triangle(S3L_Vec4 p0, S3L_Vec4 p1, S3L_Vec4 p2,\n                                 S3L_Index model, S3L_Index tri) {",
         "unsigned g_cls[4];\nstatic inline void emit_triangle(S3L_Vec4 p0, S3L_Vec4 p1, S3L_Vec4 p2,\n                                 S3L_Index model, S3L_Index tri) {\n    g_cls[model == BALL ? 0 : model < SLAB ? 1 : model < WEDGE ? 2 : 3]++;"),
    ])
else:
    patch("demo_course.c", [
        ("static bool jump_window(", "unsigned long g_iters, g_calls, g_max_call;\nstatic bool jump_window("),
        ("    int32_t h0 = PX32(ramp_h) + PX32(BALL_R) + 13;", "    unsigned long start_iters = g_iters; g_calls++;\n    int32_t h0 = PX32(ramp_h) + PX32(BALL_R) + 13;"),
        ("        v -= GRAVITY;\n        h += v;\n        dz += speed;\n        if (h > best) {", "        g_iters++; v -= GRAVITY;\n        h += v;\n        dz += speed;\n        if (h > best) {"),
        ("            v -= GRAVITY;\n            h += v;\n            dz += speed;\n            int32_t bottom", "            g_iters++; v -= GRAVITY;\n            h += v;\n            dz += speed;\n            int32_t bottom"),
        ("    return found && w->hi >= GAP_MIN + 4;", "    if (g_iters - start_iters > g_max_call) g_max_call = g_iters - start_iters;\n    return found && w->hi >= GAP_MIN + 4;"),
    ])
