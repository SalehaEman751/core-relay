// Task 10 "Compare two runs": executes a plan in the console and prints the
// same per-tick trace the raylib window prints, so the two can be diffed.
//
// Usage: compare_run manual | broken | repaired | seed <n>

#include "engine.hpp"
#include "generator.hpp"
#include "trace.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace relay;

int main(int argc, char** argv) {
    const std::string which = argc > 1 ? argv[1] : "manual";
    Level level = trainingLevel();
    Plans plans = trainingPlan();
    if (which == "broken") plans.engineer = {Cell{1, 1}, Cell{1, 0}};
    if (which == "repaired") plans.engineer = {Cell{1, 1}, std::nullopt, Cell{1, 0}};
    if (which == "seed") {
        const auto seed = static_cast<std::uint32_t>(std::strtoul(argc > 2 ? argv[2] : "2026", nullptr, 10));
        const GenerationResult g = generateMission(seed);
        if (!g.ok) { std::printf("generation failed\n"); return 1; }
        level = g.level;
        plans = g.winningPlan;
    }

    Simulation sim(level);
    sim.setPlans(plans);
    sim.startRun();
    while (!sim.finished()) {
        std::printf("%s", describeTick(sim.stepTick()).c_str());
        std::printf("%s", queueFrontsText(sim).c_str());
    }
    return 0;
}
