#include "generator.hpp"

#include <algorithm>
#include <memory>
#include <queue>
#include <random>
#include <sstream>

namespace relay {

Cell farthestCell(const Level& level, Cell start) {
    const int rows = levelRows(level);
    const int cols = levelCols(level);
    std::vector<std::vector<int>> dist(rows, std::vector<int>(cols, -1));
    const int dr[4] = {-1, 0, 1, 0}; // up, right, down, left
    const int dc[4] = {0, 1, 0, -1};

    std::queue<Cell> frontier;
    dist[start.row][start.col] = 0;
    frontier.push(start);
    Cell best = start;
    while (!frontier.empty()) {
        const Cell cur = frontier.front();
        frontier.pop();
        const int d = dist[cur.row][cur.col];
        const int bestD = dist[best.row][best.col];
        // Farther wins; on a tie the smaller row, then the smaller column, wins.
        if (d > bestD || (d == bestD && (cur.row < best.row ||
                                         (cur.row == best.row && cur.col < best.col)))) {
            best = cur;
        }
        for (int k = 0; k < 4; ++k) {
            const Cell next{cur.row + dr[k], cur.col + dc[k]};
            if (!inBounds(level, next) || isWall(level, next)) continue;
            if (dist[next.row][next.col] != -1) continue;
            dist[next.row][next.col] = d + 1;
            frontier.push(next);
        }
    }
    return best;
}

std::string planToText(const std::vector<Plans::Command>& plan) {
    if (plan.empty()) return "(empty)";
    std::string text;
    for (std::size_t i = 0; i < plan.size(); ++i) {
        if (i) text += " -> ";
        text += plan[i] ? cellName(*plan[i]) : "Wait";
    }
    return text;
}

namespace {

std::vector<Plans::Command> toCommands(const std::vector<Cell>& route) {
    return std::vector<Plans::Command>(route.begin(), route.end());
}

// Tries one carved maze. Fills 'out' and returns true when a replay wins.
bool tryMaze(const Maze& maze, std::mt19937& rng, bool forceReject,
             AttemptLog& log, GenerationResult& out) {
    log.check = maze.check;
    if (!maze.check.ok()) {
        log.note = "maze counts wrong";
        return false;
    }

    // Random carved room for the Runner (the nine odd/odd positions).
    std::vector<Cell> rooms;
    for (int r = 1; r < mazeSize; r += 2)
        for (int c = 1; c < mazeSize; c += 2) rooms.push_back({r, c});
    const Cell runner = rooms[rng() % rooms.size()];
    log.runnerRoom = runner;

    Level level{};
    level.terrain = maze.terrain;
    level.runner = runner;

    // Farthest tile = final dead end = cart parking. The tile before it is the exit.
    const Cell parking = farthestCell(level, runner);
    auto tail = findPath(level, runner, parking);
    if (!tail) { log.note = "no route to farthest tile"; return false; }
    std::vector<Cell> route{runner};               // route including the start
    route.insert(route.end(), tail->begin(), tail->end());
    route.pop_back();                              // remove the parking tile
    const int L = static_cast<int>(route.size()) - 1;
    log.routeMoves = L;
    if (L < 4) { log.note = "route shorter than four moves (L=" + std::to_string(L) + ")"; return false; }

    level.cartParking = parking;
    level.exit = route[L];
    level.gate = route[L / 2];
    level.core = route[L / 2 + 1];

    // With the gate blocked the core must be unreachable.
    const std::vector<Cell> reachable = reachableCells(level, runner, level.gate);
    if (std::find(reachable.begin(), reachable.end(), level.core) != reachable.end()) {
        log.note = "core reachable around the gate";
        return false;
    }

    const std::vector<Cell> runnerMoves(route.begin() + 1, route.end()); // excludes start
    const std::vector<SupportPlacement> placements = supportPlacements(reachable, route);
    if (placements.empty()) { log.note = "too few off-route tiles for support"; return false; }

    // Separate simulation for trials so the player's board is never touched.
    std::unique_ptr<Simulation> trial;
    ReplayHooks hooks;
    hooks.start = [&trial](const Level& lv, const Plans& p) {
        trial = std::make_unique<Simulation>(lv);
        trial->setPlans(p);
        trial->startRun();
    };
    hooks.step = [&trial]() { return trial->stepTick().result; };

    for (const SupportPlacement& place : placements) {
        Level candidate = level;
        candidate.engineer = place.engineer;
        candidate.plate = place.plate;
        candidate.scout = place.scout;
        candidate.switchTile = place.switchTile;

        auto toPlate = findPath(candidate, place.engineer, place.plate, candidate.gate);
        auto toSwitch = findPath(candidate, place.scout, place.switchTile, candidate.gate);
        if (!toPlate || !toSwitch) continue; // skip placements missing a route
        ++log.placementsTried;

        Plans direct{toCommands(*toPlate), toCommands(*toSwitch), toCommands(runnerMoves)};
        std::optional<WinningReplay> win = validateReplay(candidate, direct, hooks);
        if (!win || forceReject) {
            ++log.replaysRejected;
            continue; // try the next placement
        }

        out.level = candidate;
        out.check = maze.check;
        out.directRoutes = direct;
        out.winningPlan = win->plans;
        out.scoutDelay = static_cast<int>(win->plans.scout.size() - direct.scout.size());
        out.deliveryTick = win->deliveryTick;
        log.accepted = true;
        log.note = "accepted: placement " + std::to_string(log.placementsTried) +
                   ", Scout delay " + std::to_string(out.scoutDelay) +
                   ", delivered on tick " + std::to_string(out.deliveryTick);
        return true;
    }
    log.note = forceReject ? "every replay rejected (forced)" : "no placement produced a winning replay";
    return false;
}

} // namespace

GenerationResult generateMission(std::uint32_t seed, int maxAttempts, bool forceReject) {
    GenerationResult result;
    result.seed = seed;
    std::mt19937 rng(seed); // one generator, reused by every attempt

    for (int attempt = 1; attempt <= maxAttempts; ++attempt) {
        AttemptLog log;
        log.attempt = attempt;
        const Maze maze = generateMaze(rng);
        const bool won = tryMaze(maze, rng, forceReject, log, result);
        result.attempts.push_back(log);
        if (won) {
            result.ok = true;
            result.acceptedAttempt = attempt;
            return result;
        }
    }
    return result; // exhausted: ok == false
}

std::string describeGeneration(const GenerationResult& g) {
    std::ostringstream out;
    out << "Seed " << g.seed << ": ";
    if (!g.ok) {
        out << "FAILED after " << g.attempts.size() << " attempts - falling back to the fixed map\n";
        return out.str();
    }
    const Level& lv = g.level;
    out << "accepted on attempt " << g.acceptedAttempt << " of " << maxGenerationAttempts << "\n"
        << "  Maze checks: " << g.check.visitedRooms << " rooms visited, " << g.check.carvedPassages
        << " passages carved, " << g.check.reachableFloor << " floor tiles reachable by BFS\n"
        << mazeToText(lv.terrain)
        << "  Runner " << cellName(lv.runner) << ", gate " << cellName(lv.gate) << ", core "
        << cellName(lv.core) << ", exit " << cellName(lv.exit) << ", cart parking "
        << cellName(lv.cartParking) << "\n"
        << "  Engineer " << cellName(lv.engineer) << " -> plate " << cellName(lv.plate)
        << ", Scout " << cellName(lv.scout) << " -> switch " << cellName(lv.switchTile) << "\n"
        << "  Winning plan (Scout delay " << g.scoutDelay << ", delivered on tick " << g.deliveryTick << "):\n"
        << "    Engineer: " << planToText(g.winningPlan.engineer) << "\n"
        << "    Scout:    " << planToText(g.winningPlan.scout) << "\n"
        << "    Runner:   " << planToText(g.winningPlan.runner) << "\n";
    return out.str();
}

} // namespace relay
