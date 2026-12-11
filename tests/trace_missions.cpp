// Task 4: records the fixed-mission traces and the additional checks.
// Run it and save the output:  trace_missions.exe | Out-File -Encoding ascii docs\task4_traces.txt
#include "engine.hpp"

#include <iostream>
#include <sstream>

using namespace relay;

namespace {

int failures = 0;

Simulation fixedMission() {
    Simulation sim(trainingLevel());
    sim.setPlans(trainingPlan());
    return sim;
}

void runToEnd(Simulation& sim) {
    while (!sim.finished()) sim.stepTick();
}

std::string planText(const std::vector<Plans::Command>& plan) {
    std::ostringstream out;
    for (std::size_t i = 0; i < plan.size(); ++i) {
        if (i) out << " -> ";
        out << (plan[i] ? cellName(*plan[i]) : std::string("Wait"));
    }
    return out.str();
}

std::string resultText(const Simulation& sim) {
    std::ostringstream out;
    out << (sim.result() == ReplayResult::Delivered ? "DELIVERED" : "FAILED") << " on tick " << sim.tick();
    return out.str();
}

std::string wholeTrace(const Simulation& sim) {
    std::string text;
    for (const TickReport& t : sim.history()) text += describeTick(t);
    return text;
}

void printTrace(const Simulation& sim) {
    std::cout << wholeTrace(sim);
}

void verdict(bool pass) {
    if (!pass) ++failures;
    std::cout << "Result:   " << (pass ? "PASS (matches expectation)" : "FAIL (does not match)") << "\n\n";
}

void heading(const std::string& text) {
    std::cout << "============================================================\n"
              << text << "\n"
              << "============================================================\n";
}

} // namespace

int main() {
    const Cell A2{1, 0}, B2{1, 1}, B3{2, 1}, C3{2, 2}, D3{2, 3}, E3{2, 4}, B4{3, 1}, E4{3, 4};

    // ------------------------------------------------------------------
    heading("1. SUCCESSFUL PLAN (the plan from the manual)");
    {
        Simulation sim = fixedMission();
        std::cout << "Engineer: " << planText(sim.planOf(Robot::Engineer)) << "\n"
                  << "Scout:    " << planText(sim.planOf(Robot::Scout)) << "\n"
                  << "Runner:   " << planText(sim.planOf(Robot::Runner)) << "\n\n";
        runToEnd(sim);
        printTrace(sim);

        // Prediction made before running: positions after each tick.
        struct Predicted { Cell engineer, scout, runner, cart; };
        const Predicted predicted[4] = {
            {B2, B4, B3, E4}, {B2, B4, C3, E4}, {B2, B4, D3, E4}, {A2, B4, E3, E4}};
        bool match = sim.history().size() == 4;
        for (std::size_t i = 0; match && i < 4; ++i) {
            const TickReport& t = sim.history()[i];
            match = t.positions[0] == predicted[i].engineer && t.positions[1] == predicted[i].scout &&
                    t.positions[2] == predicted[i].runner && t.cartPosition == predicted[i].cart;
        }
        std::cout << "\nPrediction (board after each tick) vs observed trace: "
                  << (match ? "MATCH" : "MISMATCH") << "\n";
        std::cout << "Outcome: " << resultText(sim) << "\n";
        verdict(match && sim.result() == ReplayResult::Delivered && sim.tick() == 4);
    }

    // ------------------------------------------------------------------
    heading("2. FAILED PLAN (both Engineer waits removed)");
    {
        Simulation sim = fixedMission();
        sim.planOf(Robot::Engineer) = {B2, A2};
        std::cout << "Engineer: " << planText(sim.planOf(Robot::Engineer)) << "\n"
                  << "Scout:    " << planText(sim.planOf(Robot::Scout)) << "\n"
                  << "Runner:   " << planText(sim.planOf(Robot::Runner)) << "\n\n";

        std::cout << "Prediction: first blocked tick = 2; the Runner's queue front stays C3 (closed gate).\n\n";
        int firstBlocked = 0;
        std::string reason;
        Cell front{-1, -1};
        while (!sim.finished()) {
            TickReport t = sim.stepTick();
            if (!firstBlocked && t.actions[2].kind == ActionKind::Blocked) {
                firstBlocked = t.tick;
                reason = t.actions[2].reason;
                front = *sim.queue(Robot::Runner).front();
            }
        }
        printTrace(sim);
        std::cout << "\nObserved: first blocked tick = " << firstBlocked << " (" << reason
                  << "); Runner queue front = " << cellName(front) << "\n";
        std::cout << "Outcome: " << resultText(sim) << "\n";
        verdict(firstBlocked == 2 && reason == "closed gate" && front == C3 &&
                sim.result() == ReplayResult::Failed);
    }

    // ------------------------------------------------------------------
    heading("3. REPAIRED PLAN (fewest Engineer waits)");
    {
        std::cout << "Waits inserted after B2 | outcome\n";
        int fewest = -1;
        for (int waits = 0; waits <= 3; ++waits) {
            Simulation sim = fixedMission();
            std::vector<Plans::Command> engineer{B2};
            for (int i = 0; i < waits; ++i) engineer.push_back(std::nullopt);
            engineer.push_back(A2);
            sim.planOf(Robot::Engineer) = engineer;
            runToEnd(sim);
            std::cout << "  " << waits << " wait(s): " << planText(engineer) << "  =>  " << resultText(sim) << "\n";
            if (fewest < 0 && sim.result() == ReplayResult::Delivered) fewest = waits;
        }
        std::cout << "\nFewest waits that restore success: " << fewest << "\n\n";

        Simulation sim = fixedMission();
        sim.planOf(Robot::Engineer) = {B2, std::nullopt, A2};
        std::cout << "Repaired Engineer plan: " << planText(sim.planOf(Robot::Engineer)) << "\n\n";
        runToEnd(sim);
        printTrace(sim);
        std::cout << "\nOutcome: " << resultText(sim) << "\n";
        verdict(fewest == 1 && sim.result() == ReplayResult::Delivered && sim.tick() == 4);
    }

    // ------------------------------------------------------------------
    heading("4. ADDITIONAL CHECKS (each starts from the original successful plan)");
    {
        std::cout << "Check A: Clear the Scout plan\n"
                  << "Expected: the moving cart blocks E3 on tick 4; the Runner retries and wins on tick 5.\n";
        Simulation sim = fixedMission();
        sim.clearPlan(Robot::Scout);
        runToEnd(sim);
        const TickReport& t4 = sim.history()[3];
        std::cout << "Observed: tick 4 Runner action = "
                  << (t4.actions[2].kind == ActionKind::Blocked ? "BLOCKED (" + t4.actions[2].reason + ")" : "not blocked")
                  << "; " << resultText(sim) << "\n";
        verdict(t4.actions[2].kind == ActionKind::Blocked && t4.actions[2].reason == "occupied by cart" &&
                sim.result() == ReplayResult::Delivered && sim.tick() == 5);
    }
    {
        std::cout << "Check B: Delay the Scout by one tick\n"
                  << "Expected: the switch freezes the cart on E3; the Runner cannot deliver before the deadline.\n";
        Simulation sim = fixedMission();
        sim.planOf(Robot::Scout).insert(sim.planOf(Robot::Scout).begin(), std::nullopt);
        runToEnd(sim);
        std::cout << "Observed: cart frozen = " << (sim.cartFrozen() ? "yes" : "no") << " at "
                  << cellName(sim.cartPosition()) << "; " << resultText(sim) << "\n";
        verdict(sim.cartFrozen() && sim.cartPosition() == E3 && sim.result() == ReplayResult::Failed);
    }
    {
        std::cout << "Check C: Append waypoint C2\n"
                  << "Expected: the wall destination is rejected; existing commands stay intact.\n";
        Simulation sim = fixedMission();
        PlanResult r = sim.appendRoute(Robot::Runner, Cell{1, 2});
        const bool intact = sim.plans().runner == trainingPlan().runner &&
                            sim.plans().engineer == trainingPlan().engineer &&
                            sim.plans().scout == trainingPlan().scout;
        runToEnd(sim);
        std::cout << "Observed: " << (r.ok ? "accepted" : "rejected (" + r.message + ")")
                  << "; plans intact = " << (intact ? "yes" : "no") << "; " << resultText(sim) << "\n";
        verdict(!r.ok && intact && sim.result() == ReplayResult::Delivered);
    }
    {
        std::cout << "Check D: Reset and repeat\n"
                  << "Expected: both runs produce the same sequence of events and outcome.\n";
        Simulation sim = fixedMission();
        runToEnd(sim);
        const std::string first = wholeTrace(sim);
        const std::string firstResult = resultText(sim);
        sim.reset();
        runToEnd(sim);
        const bool same = wholeTrace(sim) == first && resultText(sim) == firstResult;
        std::cout << "Observed: run 1 = " << firstResult << ", run 2 = " << resultText(sim)
                  << "; traces identical = " << (same ? "yes" : "no") << "\n";
        verdict(same);
    }

    std::cout << (failures == 0 ? "ALL TASK 4 CHECKS MATCHED THEIR EXPECTATIONS\n"
                                : "SOME TASK 4 CHECKS DID NOT MATCH\n");
    return failures == 0 ? 0 : 1;
}
