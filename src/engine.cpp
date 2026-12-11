#include "engine.hpp"

#include <algorithm>
#include <cstdlib>
#include <queue>
#include <utility>

namespace relay {

int levelRows(const Level& level) { return static_cast<int>(level.terrain.size()); }

int levelCols(const Level& level) {
    return level.terrain.empty() ? 0 : static_cast<int>(level.terrain[0].size());
}

bool inBounds(const Level& level, Cell c) {
    return c.row >= 0 && c.row < levelRows(level) && c.col >= 0 && c.col < levelCols(level);
}

bool isWall(const Level& level, Cell c) {
    return level.terrain[c.row][c.col] == '#';
}

std::string cellName(Cell c) {
    return std::string(1, static_cast<char>('A' + c.col)) + std::to_string(c.row + 1);
}

std::optional<std::vector<Cell>> findPath(
    const Level& level, Cell start, Cell goal, std::optional<Cell> blocked) {
    auto open = [&](Cell c) {
        if (!inBounds(level, c)) return false;
        if (isWall(level, c)) return false;
        if (blocked && *blocked == c) return false;
        return true;
    };

    // Reject bad endpoints without producing a route.
    if (!open(start) || !open(goal)) return std::nullopt;
    if (start == goal) return std::vector<Cell>{};

    const int rows = levelRows(level);
    const int cols = levelCols(level);
    std::vector<std::vector<bool>> visited(rows, std::vector<bool>(cols, false));
    std::vector<std::vector<Cell>> parent(rows, std::vector<Cell>(cols, Cell{-1, -1}));

    // Up, right, down, left.
    const int dr[4] = {-1, 0, 1, 0};
    const int dc[4] = {0, 1, 0, -1};

    std::queue<Cell> frontier;
    visited[start.row][start.col] = true; // mark when enqueuing
    frontier.push(start);

    bool found = false;
    while (!frontier.empty()) {
        Cell current = frontier.front();
        frontier.pop();
        if (current == goal) {
            found = true;
            break;
        }
        for (int d = 0; d < 4; ++d) {
            Cell next{current.row + dr[d], current.col + dc[d]};
            if (!open(next) || visited[next.row][next.col]) continue;
            visited[next.row][next.col] = true;
            parent[next.row][next.col] = current;
            frontier.push(next);
        }
    }
    if (!found) return std::nullopt;

    // Follow parents backward from the goal, then reverse. Start is omitted.
    std::vector<Cell> route;
    for (Cell c = goal; !(c == start); c = parent[c.row][c.col]) {
        route.push_back(c);
    }
    std::reverse(route.begin(), route.end());
    return route;
}

} // namespace relay

// ===========================================================================
// Task 2: editable command lists and FIFO command queues
// ===========================================================================

namespace relay {

namespace {
int idx(Robot r) { return static_cast<int>(r); }
} // namespace

const char* robotName(Robot r) {
    switch (r) {
        case Robot::Engineer: return "Engineer";
        case Robot::Scout: return "Scout";
        case Robot::Runner: return "Runner";
    }
    return "?";
}

Simulation::Simulation(Level level)
    : level_(std::move(level)),
      positions_{level_.engineer, level_.scout, level_.runner},
      cart_(level_.cartParking) {}

std::vector<Plans::Command>& Simulation::planOf(Robot r) {
    switch (r) {
        case Robot::Engineer: return plans_.engineer;
        case Robot::Scout: return plans_.scout;
        default: return plans_.runner;
    }
}

const std::vector<Plans::Command>& Simulation::planOf(Robot r) const {
    switch (r) {
        case Robot::Engineer: return plans_.engineer;
        case Robot::Scout: return plans_.scout;
        default: return plans_.runner;
    }
}

void Simulation::setPlans(const Plans& plans) { plans_ = plans; }

Plans Simulation::plans() const { return plans_; }

Cell Simulation::plannedEnd(Robot r) const {
    Cell end = (r == Robot::Engineer) ? level_.engineer
             : (r == Robot::Scout)    ? level_.scout
                                      : level_.runner;
    for (const Plans::Command& cmd : planOf(r)) {
        if (cmd) end = *cmd; // a Wait leaves the position unchanged
    }
    return end;
}

PlanResult Simulation::appendRoute(Robot r, Cell goal) {
    if (!inBounds(level_, goal)) return {false, "target is outside the board"};
    if (isWall(level_, goal)) return {false, cellName(goal) + " is a wall"};

    auto route = findPath(level_, plannedEnd(r), goal); // planning ignores the gate
    if (!route) return {false, cellName(goal) + " is unreachable"};

    for (Cell step : *route) planOf(r).push_back(step);
    return {true, ""};
}

void Simulation::appendWait(Robot r) { planOf(r).push_back(std::nullopt); }

bool Simulation::undoLast(Robot r) {
    if (planOf(r).empty()) return false;
    planOf(r).pop_back();
    return true;
}

void Simulation::clearPlan(Robot r) { planOf(r).clear(); }

void Simulation::startRun() {
    for (Robot r : {Robot::Engineer, Robot::Scout, Robot::Runner}) {
        const auto& list = planOf(r);
        queues_[idx(r)] = std::deque<Plans::Command>(list.begin(), list.end());
    }
}

const std::deque<Plans::Command>& Simulation::queue(Robot r) const { return queues_[idx(r)]; }

Cell Simulation::position(Robot r) const { return positions_[idx(r)]; }

bool Simulation::gateOpen() const {
    return positions_[idx(Robot::Engineer)] == level_.plate;
}

std::string Simulation::blockedReason(Robot r, Cell target) const {
    const Cell from = positions_[idx(r)];
    if (std::abs(target.row - from.row) + std::abs(target.col - from.col) != 1) {
        return "not adjacent";
    }
    if (!inBounds(level_, target)) return "outside the board";
    if (isWall(level_, target)) return "wall";
    if (target == level_.gate && !gateOpen()) return "closed gate";
    for (Robot other : {Robot::Engineer, Robot::Scout, Robot::Runner}) {
        if (other != r && positions_[idx(other)] == target) {
            return std::string("occupied by ") + robotName(other);
        }
    }
    if (cart_ == target) return "occupied by cart";
    return "";
}

void Simulation::applyTileEffects(Robot r, Cell target) {
    if (r == Robot::Scout && target == level_.switchTile) cartFrozen_ = true;
    if (r == Robot::Runner) {
        if (target == level_.core) hasCore_ = true;
        if (target == level_.exit && hasCore_) delivered_ = true;
    }
    // Engineer on the plate needs no flag: gateOpen() reads its position.
}

ActionReport Simulation::executeFront(Robot r) {
    auto& q = queues_[idx(r)];
    const Cell from = positions_[idx(r)];
    ActionReport report{r, ActionKind::Idle, from, from, ""};

    if (q.empty()) return report; // empty: stay on the current tile

    const Plans::Command cmd = q.front();
    if (!cmd) { // Wait: stay one tick, remove it
        q.pop_front();
        report.kind = ActionKind::Waited;
        return report;
    }

    report.target = *cmd;
    const std::string reason = blockedReason(r, *cmd);
    if (!reason.empty()) { // blocked: stay, keep the Move for retry
        report.kind = ActionKind::Blocked;
        report.reason = reason;
        return report;
    }

    q.pop_front(); // legal: move now and apply tile effects immediately
    positions_[idx(r)] = *cmd;
    report.kind = ActionKind::Moved;
    applyTileEffects(r, *cmd);
    return report;
}

} // namespace relay
