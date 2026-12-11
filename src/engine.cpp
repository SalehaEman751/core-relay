#include "engine.hpp"

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <queue>
#include <sstream>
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

std::vector<Cell> reachableCells(const Level& level, Cell start, std::optional<Cell> blocked) {
    auto open = [&](Cell c) {
        if (!inBounds(level, c)) return false;
        if (isWall(level, c)) return false;
        if (blocked && *blocked == c) return false;
        return true;
    };

    std::vector<Cell> order;
    if (!open(start)) return order;

    const int rows = levelRows(level);
    const int cols = levelCols(level);
    std::vector<std::vector<bool>> visited(rows, std::vector<bool>(cols, false));
    const int dr[4] = {-1, 0, 1, 0};
    const int dc[4] = {0, 1, 0, -1};

    std::queue<Cell> frontier;
    visited[start.row][start.col] = true;
    frontier.push(start);
    while (!frontier.empty()) {
        Cell current = frontier.front();
        frontier.pop();
        order.push_back(current);
        for (int d = 0; d < 4; ++d) {
            Cell next{current.row + dr[d], current.col + dc[d]};
            if (!open(next) || visited[next.row][next.col]) continue;
            visited[next.row][next.col] = true;
            frontier.push(next);
        }
    }
    return order;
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

void Simulation::reset() {
    positions_ = {level_.engineer, level_.scout, level_.runner};
    cart_ = level_.cartParking;
    cartFrozen_ = false;
    hasCore_ = false;
    delivered_ = false;
    tick_ = 0;
    started_ = false;
    result_ = ReplayResult::Running;
    history_.clear();
    for (auto& q : queues_) q.clear();
}

void Simulation::startRun() {
    reset(); // fresh level state; the editable plans are untouched
    for (Robot r : {Robot::Engineer, Robot::Scout, Robot::Runner}) {
        const auto& list = planOf(r);
        queues_[idx(r)] = std::deque<Plans::Command>(list.begin(), list.end());
    }
    started_ = true;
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


// ===========================================================================
// Task 3: one simulation tick
// ===========================================================================

TickReport Simulation::stepTick() {
    if (!started_) startRun();
    if (result_ != ReplayResult::Running) return history_.back(); // run is over

    ++tick_;
    TickReport report{};
    report.tick = tick_;

    // Engineer, Scout, Runner: each actor sees every earlier change.
    int slot = 0;
    for (Robot r : {Robot::Engineer, Robot::Scout, Robot::Runner}) {
        report.actions[slot++] = executeFront(r);
    }

    if (delivered_) {
        // The Runner won: stop immediately, the cart does not move.
        report.cart = {CartAction::Stopped, cart_, cart_};
        result_ = ReplayResult::Delivered;
    } else {
        report.cart = {CartAction::Frozen, cart_, cart_};
        if (!cartFrozen_) {
            const Cell to = (cart_ == level_.cartParking) ? level_.exit : level_.cartParking;
            report.cart.to = to;
            bool occupied = false;
            for (Cell p : positions_) {
                if (p == to) occupied = true;
            }
            if (occupied) {
                report.cart.kind = CartAction::Blocked; // stays where it is
            } else {
                cart_ = to;
                report.cart.kind = CartAction::Moved;
            }
        }
        if (tick_ >= tickLimit) result_ = ReplayResult::Failed; // deadline reached
    }

    report.positions = positions_;
    report.cartPosition = cart_;
    report.gateOpen = gateOpen();
    report.coreCollected = hasCore_;
    report.delivered = delivered_;
    report.result = result_;
    history_.push_back(report);
    return report;
}

std::string describeTick(const TickReport& report) {
    std::ostringstream out;
    out << "Tick " << report.tick << "\n";

    for (const ActionReport& a : report.actions) {
        std::string label = std::string(robotName(a.robot)) + ":";
        out << "  " << std::left << std::setw(10) << label << " ";
        switch (a.kind) {
            case ActionKind::Moved:
                out << "moves " << cellName(a.from) << " -> " << cellName(a.target);
                break;
            case ActionKind::Blocked:
                out << "tries " << cellName(a.target) << " from " << cellName(a.from)
                    << ": BLOCKED (" << a.reason << ")";
                break;
            case ActionKind::Waited:
                out << "waits at " << cellName(a.from);
                break;
            case ActionKind::Idle:
                out << "idle at " << cellName(a.from) << " (no commands left)";
                break;
        }
        out << "\n";
    }

    out << "  " << std::left << std::setw(10) << "Cart:" << " ";
    switch (report.cart.kind) {
        case CartAction::Moved:
            out << "moves " << cellName(report.cart.from) << " -> " << cellName(report.cart.to);
            break;
        case CartAction::Frozen:
            out << "frozen at " << cellName(report.cart.from);
            break;
        case CartAction::Blocked:
            out << "stays at " << cellName(report.cart.from) << " (" << cellName(report.cart.to)
                << " is occupied)";
            break;
        case CartAction::Stopped:
            out << "stopped at " << cellName(report.cart.from) << " (core delivered)";
            break;
    }
    out << "\n";

    out << "  Positions: ";
    for (int i = 0; i < robotCount; ++i) {
        out << robotName(static_cast<Robot>(i)) << " " << cellName(report.positions[i]) << ", ";
    }
    out << "Cart " << cellName(report.cartPosition) << "\n";

    const char* core = report.delivered ? "delivered" : report.coreCollected ? "collected" : "not collected";
    const char* result = report.result == ReplayResult::Delivered ? "DELIVERED"
                       : report.result == ReplayResult::Failed    ? "FAILED"
                                                                  : "running";
    out << "  Gate: " << (report.gateOpen ? "open" : "closed") << " | Core: " << core
        << " | Result: " << result << "\n";
    return out.str();
}

} // namespace relay
