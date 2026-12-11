#pragma once

#include "relay_support.hpp"

#include <array>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace relay {

// ---------------------------------------------------------------------------
// Task 1: board helpers and BFS routing
// ---------------------------------------------------------------------------

// Terrain lives in Level::terrain ('#' wall, '.' walkable).
// Robots, gate, plate, switch, core, exit and cart are stored as separate Cells
// in Level, so a plate/switch/exit stays visible after a robot leaves it.

int levelRows(const Level& level);
int levelCols(const Level& level);

bool inBounds(const Level& level, Cell c);
bool isWall(const Level& level, Cell c);

// "A3" style name for printing (column letter + 1-based row).
std::string cellName(Cell c);

// BFS route from start to goal.
// - Neighbor order: up, right, down, left.
// - Cells are marked visited when enqueued; parents are recorded.
// - The returned route OMITS the start tile and INCLUDES the goal.
// - Planning goes through the gate and ignores robots/cart.
// - Returns an empty vector if start == goal (zero moves).
// - Returns std::nullopt for a wall, out-of-bounds cell, or unreachable goal.
// - 'blocked' optionally treats one extra cell as a wall (used in Task 6
//   to block the gate).
std::optional<std::vector<Cell>> findPath(
    const Level& level, Cell start, Cell goal,
    std::optional<Cell> blocked = std::nullopt);

// BFS flood fill: every floor cell reachable from start (start included),
// in BFS order (up, right, down, left). Empty if start is a wall or outside
// the board. 'blocked' is treated as a wall (Task 5 verification and Task 6
// support placement use this).
std::vector<Cell> reachableCells(
    const Level& level, Cell start, std::optional<Cell> blocked = std::nullopt);

// ---------------------------------------------------------------------------
// Task 2: editable command lists and FIFO command queues
// ---------------------------------------------------------------------------

enum class Robot { Engineer = 0, Scout = 1, Runner = 2 };
inline constexpr int robotCount = 3;

const char* robotName(Robot r);

// What happened to the robot's front command this tick.
enum class ActionKind { Moved, Blocked, Waited, Idle };

struct ActionReport {
    Robot robot;
    ActionKind kind;
    Cell from;          // position before the action
    Cell target;        // attempted destination (== from for Waited/Idle)
    std::string reason; // only filled when kind == Blocked
};

struct PlanResult {
    bool ok;
    std::string message; // why a route was rejected (empty when ok)
};

// ---------------------------------------------------------------------------
// Task 3: one simulation tick
// ---------------------------------------------------------------------------

enum class CartAction { Moved, Frozen, Blocked, Stopped };

struct CartReport {
    CartAction kind;
    Cell from;
    Cell to; // attempted destination (== from when frozen or stopped)
};

// Everything that happened in one tick, for the console trace and the UI.
struct TickReport {
    int tick;
    std::array<ActionReport, 3> actions; // Engineer, Scout, Runner (processing order)
    CartReport cart;
    std::array<Cell, 3> positions;       // robot positions after the tick
    Cell cartPosition;
    bool gateOpen;
    bool coreCollected;
    bool delivered;
    ReplayResult result;
};

// Multi-line text: positions, attempted commands, blocked reasons,
// gate state, core status and result.
std::string describeTick(const TickReport& report);

// Holds the level, the editable plans, the three FIFO queues and the live
// state of the run. It has no raylib dependency, so the console tests and the
// window can both use it.
class Simulation {
public:
    explicit Simulation(Level level);

    // ----- Planning (editable lists) -----
    // Mutable access so tests and the UI can edit a list directly.
    std::vector<Plans::Command>& planOf(Robot r);
    const std::vector<Plans::Command>& planOf(Robot r) const;
    void setPlans(const Plans& plans);
    Plans plans() const;

    // Where the robot would stand after running its whole editable list.
    Cell plannedEnd(Robot r) const;

    // BFS from plannedEnd(r) to goal; appends one Move per tile.
    // A wall, out-of-bounds or unreachable goal is rejected and the list is
    // left untouched. Goal == plannedEnd adds zero moves and is accepted.
    PlanResult appendRoute(Robot r, Cell goal);
    void appendWait(Robot r);
    bool undoLast(Robot r);   // removes the last command; false if empty
    void clearPlan(Robot r);

    // ----- Execution (FIFO queues) -----
    // Restores the initial level and tick 0, clears the run history and the
    // queues. The editable plans are kept.
    void reset();

    // reset() and then copies the three editable lists into fresh FIFO queues.
    void startRun();

    // Task 3: advances one tick. Order: Engineer, Scout, Runner, then cart.
    // Each actor sees all earlier changes. If the Runner delivers the core the
    // run stops at once (the cart does not move). Otherwise the cart tries its
    // other endpoint (and stays if occupied) unless frozen. An unfinished run
    // fails after tick 12. Starts a run automatically if none is active.
    // Once the run is finished, further calls return the last report unchanged.
    TickReport stepTick();

    // The Task 2 table for one robot: legal Move -> move and apply tile
    // effects now, remove it; blocked Move -> stay, record reason, keep it;
    // Wait -> stay one tick, remove it; empty queue -> stay.
    ActionReport executeFront(Robot r);

    // ----- State queries -----
    const Level& level() const { return level_; }
    const std::deque<Plans::Command>& queue(Robot r) const;
    Cell position(Robot r) const;
    Cell cartPosition() const { return cart_; }
    bool gateOpen() const;     // open exactly while the Engineer stands on the plate
    bool cartFrozen() const { return cartFrozen_; }
    bool hasCore() const { return hasCore_; }
    bool delivered() const { return delivered_; }
    int tick() const { return tick_; }
    ReplayResult result() const { return result_; }
    bool finished() const { return result_ != ReplayResult::Running; }
    const std::vector<TickReport>& history() const { return history_; }

private:
    std::string blockedReason(Robot r, Cell target) const;
    void applyTileEffects(Robot r, Cell target);

    Level level_;
    Plans plans_;
    std::array<std::deque<Plans::Command>, robotCount> queues_;
    std::array<Cell, robotCount> positions_;
    Cell cart_;
    bool cartFrozen_ = false;
    bool hasCore_ = false;
    bool delivered_ = false;
    int tick_ = 0;
    bool started_ = false;
    ReplayResult result_ = ReplayResult::Running;
    std::vector<TickReport> history_;
};

} // namespace relay
