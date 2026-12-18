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
| `SPHERE` | radius | ball, coins, barriers |
| `RECTANGLE` | AABB half-extents, z-roll | runway |
| `RAMP` | triangular prism | no |
| `DIAMOND` | octahedron AABB | no |

- Roll is handled by rotating into local XY (`world_to_local_xy` / `local_to_world_xy`).
- `ContactInfo`: `hit`, `delta` (push-out for A), `unknown_delta` (origins inside the solid, or a zero delta, e.g. fast objects tunnelling).
- Physics applies `delta` to the player only (A is always the player).
- All math is `fp6_t`, with `fp6_pro_t` (32-bit) for squared distances and `fp6_sqrt_pro`.
