#pragma once

#include "engine.hpp"
#include "maze.hpp"
#include "relay_support.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace relay {

// ---------------------------------------------------------------------------
// Task 6: place objectives on a carved maze and verify a winning replay
// ---------------------------------------------------------------------------

inline constexpr int maxGenerationAttempts = 100;

// Why one attempt (one carved maze) was accepted or rejected.
struct AttemptLog {
    int attempt = 0;
    MazeCheck check;          // Task 5 counts for this maze
    Cell runnerRoom{-1, -1};
    int routeMoves = 0;       // L, the Runner's moves from start to exit
    int placementsTried = 0;  // placements whose two support routes existed
    int replaysRejected = 0;  // of those, how many validateReplay() rejected
    bool accepted = false;
    std::string note;         // one-line reason, for the console and the UI
};

struct GenerationResult {
    bool ok = false;               // false: all attempts failed, use the fixed map
    std::uint32_t seed = 0;
    int acceptedAttempt = 0;       // 1-based attempt number, 0 when !ok
    Level level{};                 // valid only when ok
    MazeCheck check;               // counts of the accepted maze
    Plans directRoutes;            // Engineer->plate, Scout->switch, Runner->exit
    Plans winningPlan;             // directRoutes with the Scout delay that won
    int scoutDelay = 0;            // waits inserted before the Scout's route
    int deliveryTick = 0;          // tick on which the winning replay delivered
    std::vector<AttemptLog> attempts;
};

// One std::mt19937 is seeded from 'seed' and reused across all attempts.
// 'forceReject' makes every replay count as rejected so the exhaustion branch
// (failure message + fixed map) can be tested.
GenerationResult generateMission(std::uint32_t seed,
                                 int maxAttempts = maxGenerationAttempts,
                                 bool forceReject = false);

// Farthest floor tile from 'start' by BFS distance. Ties: smallest row, then
// smallest column. 'start' itself if nothing else is reachable.
Cell farthestCell(const Level& level, Cell start);

// Multi-line summary (seed, attempt, counts, objectives, plan) for the console.
std::string describeGeneration(const GenerationResult& result);

// "B2 -> Wait -> A2" style text for one robot's plan.
std::string planToText(const std::vector<Plans::Command>& plan);

} // namespace relay
