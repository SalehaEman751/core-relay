# Task 4 - Fixed mission traces and notes

Full console output: `docs/task4_traces.txt` (produced by `trace_missions.exe`).

## 1. Successful plan

| Robot | Commands |
|---|---|
| Engineer | B2, Wait, Wait, A2 |
| Scout | B4 |
| Runner | B3, C3, D3, E3 |

Predicted board after each tick, and the observed trace matched on every tick:

| Tick | Engineer | Scout / cart | Runner |
|---|---|---|---|
| 1 | B2 (gate opens) | B4, switch freezes cart at E4 | B3 |
| 2 | waits at B2 | cart stays at E4 | C3 (inside the gate) |
| 3 | waits at B2 | cart stays at E4 | D3, core collected |
| 4 | A2 (gate closes) | cart stays parked | E3, delivered, result DELIVERED |

## 2. Failed plan (both Engineer waits removed)

Engineer plan: B2, A2.

- **Prediction:** the first blocked tick is tick 2, and the command left at the front of the Runner's queue is C3.
- **Observed:** on tick 2 the Runner tries C3 from B3 and is blocked by the closed gate. C3 stays at the front of the queue and the Runner retries on every later tick. The run ends FAILED at tick 12 with the Runner still on B3.

## 3. Repaired plan

Engineer plan: B2, Wait, A2 (one wait). Result: DELIVERED on tick 4.

| Waits after B2 | Result |
|---|---|
| 0 | FAILED (tick 12) |
| 1 | DELIVERED (tick 4) |
| 2 | DELIVERED (tick 4) |
| 3 | DELIVERED (tick 4) |

The fewest waits that restore success is **one**.

### Why a shorter plan fails

Within each tick the Engineer acts before the Runner, and the gate is open only while the Engineer stands on the plate (B2). The Runner reaches B3 on tick 1 and needs tick 2 to step into the gate at C3.

- With **no wait**, the Engineer leaves B2 for A2 on tick 2, before the Runner acts. The gate is already closed when the Runner tries to enter C3, so the move is blocked. The Runner can never enter again, because the Engineer has no commands left to return to the plate.
- With **one wait**, the Engineer is still on B2 during tick 2, so the gate is open and the Runner enters C3. On tick 3 the Engineer leaves and the gate closes, but a robot already inside a closed gate may leave, so the Runner moves on to D3 and finishes on tick 4.

The original plan's second wait is therefore not needed, although it is harmless.

## 4. Additional checks (each starts from the original successful plan)

| Change | Expected | Observed | Result |
|---|---|---|---|
| Clear the Scout plan | The moving cart blocks E3 on tick 4; the Runner retries and wins on tick 5 | Tick 4 Runner blocked (occupied by cart); DELIVERED on tick 5 | PASS |
| Delay the Scout by one tick | The switch freezes the cart on E3; the Runner cannot deliver before the deadline | Cart frozen at E3; FAILED on tick 12 | PASS |
| Append waypoint C2 | The wall destination is rejected; existing commands stay intact | Rejected (C2 is a wall); plans intact; DELIVERED on tick 4 | PASS |
| Reset and repeat | Both runs produce the same events and outcome | Both DELIVERED on tick 4; traces identical | PASS |
