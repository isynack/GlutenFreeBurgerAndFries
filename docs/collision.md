# Collision

`digital/core/src/collision.c`, `include/collision.h`.

```mermaid
flowchart TD
    A["collision_check(A,posA,rollA, B,posB,rollB)"] --> B[skinA = closest on A to B origin]
    B --> C[pB = closest on B to skinA]
    C --> D[pA = closest on A to pB]
    D --> E{pA inside B?}
    E -->|no| N[no hit]
    E -->|yes| F{A is SPHERE?}
    F -->|yes| G["delta = (posA - closestB(posA)) * (r - dist) / dist<br/>dist == 0 → unknown_delta"]
    F -->|no| H["delta = skinB - skinA<br/>(rect vs rect, no roll: keep smallest axis only)"]
```

- Convex-vs-convex via closest-point queries, not SAT or GJK.
- Collider types:

| Type | Shape | Used by the course |
|---|---|---|
| `SPHERE` | radius | ball, coins |
| `RECTANGLE` | AABB half-extents, z-roll | no (platforms were tried, see below) |
| `RAMP` | triangular prism | no |
| `DIAMOND` | octahedron AABB | no |

- Roll is handled by rotating into local XY (`world_to_local_xy` / `local_to_world_xy`).
- `ContactInfo`: `hit`, `delta` (push-out for A), `unknown_delta` (origins inside the solid, or a zero delta, e.g. fast objects tunnelling).
- Physics applies `delta` to the player only (A is always the player).
- All math is `fp6_t`, with `fp6_pro_t` (32-bit) for squared distances and `fp6_sqrt_pro`.

## Known limits

Measured while building the platform course. These are why platforms aren't physics objects.

| Limit | Evidence |
|---|---|
| A resting sphere is only detected reliably when the box origin is near it | thin 80 px box, 10° roll: the ball falls straight through (+134 px) |
| Shallow penetrations are missed toward a box's ends | the sphere's surface point is picked toward the box origin, so the angle gets shallow. 12 px tiles, 16 px thick, rolled ±8°: 11–13% of falling balls tunnel through near the lateral ends, whatever the tile size (6×8 up to 8×24) |
| `unknown_delta` | once the ball centre is inside the box there is no push-out, so a tunnelled ball keeps falling |
| `RAMP` takes no roll | `collision_closest_point` / `collision_point_in_collider` don't pass `roll` for it |
| `RAMP` doesn't detect a sphere on its slope | 24–48 px ramps: contact on 4–72% of ticks, and the ball falls through (up to 77 px of error). The prism's origin is on the slope, so only a ball within one radius of it is seen |

- Fix, if wanted: for a sphere A, take `q = closest_point(B, centre_A)`, hit if `|centre_A - q| <= r`, `delta = (centre_A - q) * (r - d) / d`. That's exact for any convex B and would cover boxes and ramps. `RAMP` would still need a roll.
- Not changed. `test_collision`, `test_physics` and `test_raster` pass as before.

