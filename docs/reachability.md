# Reachability

The promise: from any platform, a ball steered at the joystick's real top speed can get to the next one, and the only ways to die are mistakes (leaving the lane, touching a wall, not steering). Two halves: the generator **plans** every pad so it is true, and a set of programs **plays** whole runs to find out if it is.

```mermaid
flowchart LR
    subgraph Plan["plan (demo_course.c, at spawn)"]
        A[jump_window / fly] --> B[lane + arrival]
        B --> C[block start]
        A --> D[u2: tilt uncertainty]
    end
    subgraph Check["check (digital/tools, core/tests)"]
        E[sweep: 4 policies x seeds x 18 levels]
        F[test_course]
        G[trace one failing run]
    end
    Plan --> Check
    G -->|a cause| Plan
```

Run it all with `digital/tools/reach.sh [levels=18] [seeds=100]`. It builds what it needs, runs `test_course` and the sweep, and exits non-zero if anything is off.

## What is planned

| Question | How the generator answers it |
|---|---|
| Can the ball clear the next pad's front edge, and land on its flat part? | `fly()` flies a ball off the ramp with the physics' own integrator and checks both. `jump_window()` tries every gap from 8 to 250 px (step 4) and keeps the range that works. A gap near the top of that range is chosen |
| What if the two tops are tilted differently? | `u2` is the worst height difference between them at the same x: (half width − 3) × tan for each pad. A rotating pad counts as level at takeoff (it levels out before its ramp) and as its faded amplitude at landing |
| What does the boost do to it? | The launch speed is the ramp's rise rate × 8/5, in `fly()` and in the physics alike, so the window is for the real jump |
| Where may the next ramp lane go? | the ball slides 27/32 px per px of forward travel. The lane is placed within 60% of what it can cover in the flight (third-size pad) or the flight plus the flat part (full pad). The pad's centre is set so the ball's path is on it when its front arrives |
| Can a block get in the way of a ball that is crossing? | Blocks only patrol the two lanes the ramp isn't in, and start after the ball has had time to land and cross: `landing + (distance to the lane ÷ 27/32 × 1.4) + 8 px`. A ball in the ramp lane is at least 7.6 px from one, contact is 6 |
| What if nothing works? | retry with no rotation and no roll, then a longer pad. If all three fail `demo_course_fallbacks()` counts it. It's 0 everywhere |

The reasoning has margins on purpose: 2 px of clearance at the front edge, 6 px short of the next ramp, 60% of reach, 27 raw steering when the stick gives about 30.

## What is held at run time

- The ball is held on the surface by its velocity (see [course-generation.md](course-generation.md#ball-support)). "Held" is judged by position. That is what makes the launch the one that was planned.
- On a wedge the height is the lane's centre line, so steering across a tilted ramp can't change the launch.
- Dying needs one of: more than 4 px under a surface, a tunnel wall, a block, or `y ≥ 16 px`.

## How it is checked

All of these link the real core sources. None of them re-implement the game.

| Check | Where | What it shows |
|---|---|---|
| `sweep` | `digital/tools/sweep.c` | Whole runs through every level (18 × 1,250 ticks, with the speed rise and the level changes), for N seeds, per policy |
| `test_course` | `digital/core/tests/test_course.c` | The same with 24 seeds, plus the layout, children, tunnel and ramp checks |
| `trace` / `sweep ... vmode vseed` | `digital/tools/` | The last ticks of one failing run: ball, pads, steering |
| `plancost` | `digital/tools/plancost.c` | What planning costs per pad |
| `probe_*`, `jump.py` | `digital/tools/` | The engine measurements behind the design, and the first prototype of the jump window |

### The policies

| Mode | Behaviour | Must |
|---|---|---|
| 0 good | aim for the ramp lane of the pad the ball is over or flying toward | never die |
| 1 worst edge | the same, but 4 px off the lane's centre, away from the next lane | never die |
| 2 never steer | stick centred | die in every run |
| 3 reckless | chase the nearest block | die in every run |

- Every policy asks for the sideways move it wants, and the raw steering is `wanted * 32 / speed`, limited to 27. The game scales steering with speed, so a fixed full-stick push would chatter at high speed. (This was found when the worst-edge policy died at tunnel mouths: the bot, not the game.)
- A pad's lane is `ramp_base.x` in `CoursePad`. Once the ball is past a pad's ramp the pad is behind it, so the target is the next pad's lane.
- The worst-edge policy is the adversarial case for the lane reasoning: it uses the whole of the lane's tolerance.
- Modes 2 and 3 are **controls**. If the course could be survived without steering, or the blocks didn't kill, then 0 and 1 would prove nothing. So those must fail every run.

### What the numbers have been

| Check | Result |
|---|---|
| good and worst edge, 100 seeds × 18 levels | 0 deaths, 0 fallback pads (about 2M ticks each) |
| never steer, reckless | 100 of 100 runs die, all on level 1 |
| every gap 24 px too wide (a deliberate fault) | all 20 runs die on level 1 |

The last one was done once, by patching a copy of the generator, to see the sweep catch a bad plan.

## Reading a failure

Run `build/tools/sweep 18 20 0 0 3` and look at `deaths by level` and the phase of each first death: `phase=2` is a barrier (a block, a crash into a front or a ramp's side, a tunnel wall) and `phase=3` is a fall. Then `build/tools/sweep 18 20 <mode> <seed>` prints the last 80 ticks of that run: ball x, y, vy, steering, and the first three pads (z range, top y, x, roll).

| Seen | Usually |
|---|---|
| the ball's vy jumps by more than 1 px/tick as it reaches a ramp, then falls ballistic | it was released by a velocity test and not held by position |
| landing 2–4 px low, mostly after sideways steering on a ramp | the height followed the tilted surface at the ball's x, not the lane's centre line |
| deaths only at the highest speeds and only for the worst-edge policy | the bot's steering gain: ask for a move, not a push |
| deaths at one level change | a pad planned for the old speed, and flown at the new one |
| `fallbacks > 0` | the window was empty for every try: look at `u2` and the pad's flat length |

## What it is not

- It is not a proof. It is a planner with margins, and a search over many seeds and levels with policies chosen to be hard. A rare combination can slip through. A failure would show as a death in `reach.sh` once found.
- The policies are not the whole of the player: they never go for the coins in the side lanes or into a tunnel wall on purpose (except reckless and wall-push, which must die).
- Speed changes on level boundaries. Pads planned at the old speed are flown at the new one. The sweep crosses 17 of them per run, and the margins cover it.
- The steering the plan relies on is 27 raw. If `main.c`'s stick mapping gets slower than that, the plan is wrong.
- Nothing here runs on the PIC. The planner and the game code are the same, and the xc16 build is checked for warnings.
