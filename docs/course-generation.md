# Course generation

`digital/core/src/demo_course.c`. The file still has "demo" in its name, but it's the real level generator.

```mermaid
flowchart TD
    S[demo_start] --> S1[physics_init, seed rng ^= time or TMR1]
    S1 --> S2[spawn ball + runway]
    T[demo_prepare each tick] --> T1{row 0 barrier z > -10px?}
    T1 -->|yes| R[keep row]
    T1 -->|no| T2[despawn row, spawn_row]
    T2 --> R1["pick coin_lane 0..2 (lane spacing 14px)"]
    R1 --> R2["1-2 barriers at z = end,<br/>in lanes that aren't coin_lane"]
    R2 --> R3["4-6 coins, spacing ≥ 12 ticks of travel (min 16px)<br/>x random-walks toward the gap"]
```

- Barrier row = 3 lanes. Each barrier wall leaves one lane open, and the coin trail curves toward that open lane so the player is guided to it.
- Row layout is fixed in `row[ROW_SIZE = 8]`: slots 0–1 are barriers, 2–7 are coins. The first object is always a barrier, so collecting a coin can't make the rest of the row vanish.
- `next_x` clamps each coin's x to ±18 px. It also keeps the trail reachable at ≤4 px per step (10 for the first coin), so it ends in the open lane.
- Coin spacing scales with the scroll speed so there are always at least 12 ticks between coins.
- Only one row exists at a time. A new row spawns when the previous barrier passes z = -10 px. Missed coins are despawned once they pass z < -10 px.
- RNG is xorshift16 (7/9/8). It's seeded with `time(NULL)` on SDL and `TMR1` on the PIC, and XOR'd in on each restart so the stream keeps moving.
- `demo_prepare` also writes the player's x velocity (steering) and the runway's scroll-cancelling velocity.
