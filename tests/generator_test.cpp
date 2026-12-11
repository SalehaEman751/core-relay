// Task 6 console checks: objective placement, replay validation and the
// generation checks (100 attempts, forced rejection, same seed twice).
//
// Usage: generator_test [seed]   (default seed 2026)

#include "generator.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace relay;

static int failures = 0;

static void expect(const std::string& name, bool condition) {
    if (!condition) ++failures;
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << "\n";
}

static bool sameLevel(const Level& a, const Level& b) {
    return a.terrain == b.terrain && a.engineer == b.engineer && a.scout == b.scout &&
           a.runner == b.runner && a.plate == b.plate && a.gate == b.gate &&
           a.switchTile == b.switchTile && a.core == b.core && a.exit == b.exit &&
           a.cartParking == b.cartParking;
}

static bool samePlans(const Plans& a, const Plans& b) {
    return a.engineer == b.engineer && a.scout == b.scout && a.runner == b.runner;
}

// Every rule from the Task 6 description, checked on an accepted mission.
static bool missionRulesHold(const GenerationResult& g) {
    const Level& lv = g.level;
    // Runner in a carved room.
    if (lv.runner.row % 2 == 0 || lv.runner.col % 2 == 0) return false;
    // Parking is the farthest tile (ties by row, then column).
    if (!(farthestCell(lv, lv.runner) == lv.cartParking)) return false;
    // Route (with start) ends at the exit; parking follows the exit.
    auto toParking = findPath(lv, lv.runner, lv.cartParking);
    if (!toParking || toParking->size() < 2) return false;
    std::vector<Cell> route{lv.runner};
    route.insert(route.end(), toParking->begin(), toParking->end() - 1);
    const int L = static_cast<int>(route.size()) - 1;
    if (L < 4) return false;
    if (!(route[L] == lv.exit) || !(route[L / 2] == lv.gate) || !(route[L / 2 + 1] == lv.core)) return false;
    // Gate blocked: core unreachable; supports reach their objectives.
    auto reach = reachableCells(lv, lv.runner, lv.gate);
    if (std::find(reach.begin(), reach.end(), lv.core) != reach.end()) return false;
    if (!findPath(lv, lv.engineer, lv.plate, lv.gate)) return false;
    if (!findPath(lv, lv.scout, lv.switchTile, lv.gate)) return false;
    // Four distinct support positions, none on the Runner's route.
    const Cell support[4] = {lv.engineer, lv.plate, lv.scout, lv.switchTile};
    for (int i = 0; i < 4; ++i) {
        for (int j = i + 1; j < 4; ++j)
            if (support[i] == support[j]) return false;
        if (std::find(route.begin(), route.end(), support[i]) != route.end()) return false;
    }
    return true;
}

int main(int argc, char** argv) {
    const std::uint32_t seed = argc > 1 ? static_cast<std::uint32_t>(std::strtoul(argv[1], nullptr, 10)) : 2026u;

    // ---- One seed in detail (for the report) ----
    const GenerationResult g = generateMission(seed);
    std::cout << describeGeneration(g) << "\n";
    std::cout << "Attempt log:\n";
    for (const AttemptLog& a : g.attempts) {
        std::cout << "  attempt " << a.attempt << ": runner " << cellName(a.runnerRoom)
                  << ", L=" << a.routeMoves << ", placements tried " << a.placementsTried
                  << ", replays rejected " << a.replaysRejected << " - " << a.note << "\n";
    }
    std::cout << "\n";

    expect("Seed " + std::to_string(seed) + " produces an accepted mission", g.ok);
    expect("Accepted maze counts: 9 rooms, 8 passages, 17 reachable floor tiles", g.check.ok());
    expect("Accepted mission obeys every Task 6 placement rule", g.ok && missionRulesHold(g));
    expect("Winning replay delivers by tick 12", g.ok && g.deliveryTick >= 1 && g.deliveryTick <= tickLimit);

    // ---- Replay the winning plan in a fresh Simulation (what the window does) ----
    if (g.ok) {
        Simulation sim(g.level);
        sim.setPlans(g.winningPlan);
        sim.startRun();
        TickReport last{};
        while (!sim.finished()) last = sim.stepTick();
        std::cout << "\nReplay of the winning plan:\n";
        for (const TickReport& t : sim.history()) std::cout << describeTick(t);
        expect("Fresh replay delivers on the same tick", last.result == ReplayResult::Delivered &&
                                                         last.tick == g.deliveryTick);
        sim.reset();
        sim.startRun();
        while (!sim.finished()) sim.stepTick();
        expect("Reset and repeat gives the same outcome", sim.result() == ReplayResult::Delivered &&
                                                          sim.tick() == g.deliveryTick);
    }

    // ---- Same seed twice in the same build ----
    const GenerationResult again = generateMission(seed);
    expect("Same seed twice: identical layout, plan and attempt number",
           again.ok == g.ok && again.acceptedAttempt == g.acceptedAttempt &&
           sameLevel(again.level, g.level) && samePlans(again.winningPlan, g.winningPlan));

    // ---- Forced rejection: every replay rejected, 100 attempts, then fail ----
    const GenerationResult forced = generateMission(seed, maxGenerationAttempts, true);
    std::cout << "\nForced rejection: " << describeGeneration(forced);
    expect("Forced rejection exhausts exactly 100 attempts and reports failure",
           !forced.ok && forced.attempts.size() == static_cast<std::size_t>(maxGenerationAttempts));

    // ---- Many seeds ----
    int accepted = 0, rulesOk = 0, firstTry = 0;
    const int seeds = 200;
    for (std::uint32_t s = 1; s <= static_cast<std::uint32_t>(seeds); ++s) {
        const GenerationResult r = generateMission(s);
        if (!r.ok) continue;
        ++accepted;
        rulesOk += missionRulesHold(r);
        firstTry += r.acceptedAttempt == 1;
    }
    std::cout << "\nSeeds 1-" << seeds << ": " << accepted << " accepted, " << firstTry
              << " on the first attempt\n";
    expect("Seeds 1-200 all produce an accepted mission", accepted == seeds);
    expect("Seeds 1-200 all obey the placement rules", rulesOk == accepted);

    std::cout << (failures == 0 ? "\nAll Task 6 checks passed.\n" : "\nSome Task 6 checks FAILED.\n");
    return failures == 0 ? 0 : 1;
}
