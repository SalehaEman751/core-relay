# Task 10 - Playtest both levels

Window log for every demonstration below: `docs/task10_window_log.txt`
(the console output of `core_relay` during one session).

## Demonstrations

| Demonstration | What we did | Evidence | Result |
|---|---|---|---|
| Pause and step | Fixed map, repaired plan. Run, Pause at tick 2, waited 5 s, Step once. | `screenshots/task10_pause_start.png` (tick 2), `task10_pause_after_5s.png` (still tick 2, board still drawn and buttons respond), `task10_after_step.png` (tick 3) | PASS - tick fixed during the pause, exactly one tick on Step |
| Compare two runs | Ran the same plans in the console (`compare_run`) and in the window, then diffed the per-tick output (positions, actions, gate, core, result and queue fronts). | `docs/task10_compare.txt` | PASS - all 6 runs identical tick by tick |
| Change map size | Generated seed 2026 (7 x 7, 85 px tiles). Selected the Engineer on B2 and clicked pixel (557, 198), near the right edge of tile F2. | `screenshots/task10_edge_plan.png`, log line `Plan Engineer: B3 -> ... -> F2` | PASS - the highlighted endpoint is F2, the clicked cell |
| Repeat a seed | Generated seed 2026 twice in the same session (same layout, attempt 1 both times). Loaded the verified plan, Run -> delivered on tick 11. Reset, Run again -> delivered on tick 11 with an identical trace. | `screenshots/task10_seed_run1.png`, `task10_seed_run2.png`, `docs/task10_compare.txt` | PASS |
| Forced rejection (Task 6 check) | Turned "Reject: ON" and pressed Generate. | `screenshots/task10_forced_reject.png` | PASS - "Generation FAILED for seed 2026 after 100 attempts. Fixed map loaded." and the fixed map is playable |

## Broken Engineer plan in the window

1. Loaded **Broken plan** (Engineer: B2 -> A2). Pressed Run.
2. Tick 2: the gate tile C3 turns red with "closed gate"; the event list shows
   `Tick 2 | Runner at B3 | C3 blocked by closed gate | Move retained`, and the
   Runner's next command stays `Move C3`.
3. The run ends `FAILED - core not delivered by tick 12`
   (`screenshots/task10_broken_failed.png`).
4. Reset, selected the Engineer, Clear Plan, clicked B2, Wait, clicked A2
   (Engineer: B2 -> Wait -> A2). Run -> `DELIVERED on tick 4`
   (`screenshots/task10_repaired_win.png`).

## Classmate playtest

<!-- Fill this in after a classmate has used the game. -->

- **Classmate:** Ayesha Asif
- **Task given:** start from the broken Engineer plan, find the failed move, Reset, edit the plan and win.
- **Did they find the failed move?** Yes, on tick 2. The gate tile turned red with "closed gate" and the Runner could not enter C3.
- **How did they repair it?** She pressed Reset, cleared the Engineer's plan and entered B2 → Wait → A2, adding one Wait so the Engineer stayed on the plate.
- **Outcome:** Delivered on tick 4.
- **Observation (what helped or confused them):** The red gate tile helped them find the problem quickly.
