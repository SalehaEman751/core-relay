#include "engine.hpp"

#include <iostream>
#include <sstream>

using namespace relay;

static int failures = 0;

static void expect(const std::string& name, bool condition) {
    if (!condition) ++failures;
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << "\n";
}

static Simulation fixedMission() {
    Simulation sim(trainingLevel());
    sim.setPlans(trainingPlan());
    return sim;
}

static std::string wholeTrace(const Simulation& sim) {
    std::string text;
    for (const TickReport& t : sim.history()) text += describeTick(t);
    return text;
}

static void runToEnd(Simulation& sim) {
    while (!sim.finished()) sim.stepTick();
}

int main() {
    const Cell A2{1, 0}, B2{1, 1}, B3{2, 1}, C3{2, 2}, D3{2, 3}, E3{2, 4}, B4{3, 1}, E4{3, 4};

    // ----- Fixed mission: the expected trace from the manual -----
    {
        Simulation sim = fixedMission();
        std::cout << "=== Fixed mission console trace ===\n";

        TickReport t1 = sim.stepTick();
        std::cout << describeTick(t1);
        expect("Tick 1: Engineer opens the gate at B2",
               t1.positions[0] == B2 && t1.gateOpen);
        expect("Tick 1: Scout reaches the switch and freezes the cart at E4",
               t1.positions[1] == B4 && t1.cart.kind == CartAction::Frozen && t1.cartPosition == E4);
        expect("Tick 1: Runner moves to B3", t1.positions[2] == B3 && t1.result == ReplayResult::Running);

        TickReport t2 = sim.stepTick();
        std::cout << describeTick(t2);
        expect("Tick 2: Engineer waits at B2, Runner enters the gate at C3",
               t2.actions[0].kind == ActionKind::Waited && t2.positions[0] == B2 && t2.positions[2] == C3);

        TickReport t3 = sim.stepTick();
        std::cout << describeTick(t3);
        expect("Tick 3: Runner collects the core at D3", t3.positions[2] == D3 && t3.coreCollected);

        TickReport t4 = sim.stepTick();
        std::cout << describeTick(t4);
        expect("Tick 4: Engineer returns to A2 and the gate closes", t4.positions[0] == A2 && !t4.gateOpen);
        expect("Tick 4: Runner delivers at E3, result Delivered",
               t4.positions[2] == E3 && t4.delivered && t4.result == ReplayResult::Delivered);
        expect("Win stops the run at once: the cart does not move", t4.cart.kind == CartAction::Stopped &&
               t4.cartPosition == E4);

        TickReport again = sim.stepTick();
        expect("Finished run does not advance further", again.tick == 4 && sim.tick() == 4);
        std::cout << "\n";
    }

    // ----- Repair the plan (Task 4 behaviour, checks stepTick order) -----
    {
        Simulation sim = fixedMission();
        sim.planOf(Robot::Engineer) = {B2, A2}; // both Engineer waits removed
        TickReport t1 = sim.stepTick();
        TickReport t2 = sim.stepTick();
        expect("No waits: tick 1 is fine", t1.actions[2].kind == ActionKind::Moved);
        expect("No waits: first blocked tick is tick 2 (closed gate)",
               t2.actions[2].kind == ActionKind::Blocked && t2.actions[2].reason == "closed gate");
        expect("No waits: C3 stays at the front of the Runner's queue",
               sim.queue(Robot::Runner).size() == 3 && *sim.queue(Robot::Runner).front() == C3);
        runToEnd(sim);
        expect("No waits: run fails at tick 12", sim.result() == ReplayResult::Failed && sim.tick() == 12);
    }
    {
        Simulation sim = fixedMission();
        sim.planOf(Robot::Engineer) = {B2, std::nullopt, A2}; // one wait
        runToEnd(sim);
        expect("One Engineer wait is enough: delivered on tick 4",
               sim.result() == ReplayResult::Delivered && sim.tick() == 4);
    }

    // ----- Additional checks from Task 4 -----
    {
        Simulation sim = fixedMission();
        sim.clearPlan(Robot::Scout);
        runToEnd(sim);
        const TickReport& t4 = sim.history()[3];
        expect("Clear Scout plan: moving cart blocks E3 on tick 4",
               t4.actions[2].kind == ActionKind::Blocked && t4.actions[2].reason == "occupied by cart");
        expect("Clear Scout plan: Runner retries and wins on tick 5",
               sim.result() == ReplayResult::Delivered && sim.tick() == 5);
    }
    {
        Simulation sim = fixedMission();
        sim.planOf(Robot::Scout).insert(sim.planOf(Robot::Scout).begin(), std::nullopt);
        runToEnd(sim);
        expect("Delay Scout one tick: switch freezes the cart on E3", sim.cartFrozen() &&
               sim.cartPosition() == E3);
        expect("Delay Scout one tick: Runner cannot deliver, run fails",
               sim.result() == ReplayResult::Failed && sim.tick() == 12);
    }
    {
        Simulation sim = fixedMission();
        PlanResult rejected = sim.appendRoute(Robot::Runner, Cell{1, 2}); // C2 wall
        expect("Append C2: wall rejected", !rejected.ok);
        expect("Append C2: existing commands intact",
               sim.plans().runner == trainingPlan().runner && sim.plans().engineer == trainingPlan().engineer);
        runToEnd(sim);
        expect("Append C2: mission still succeeds", sim.result() == ReplayResult::Delivered);
    }

    // ----- Reset keeps the plans and repeats exactly -----
    {
        Simulation sim = fixedMission();
        runToEnd(sim);
        const std::string first = wholeTrace(sim);
        sim.reset();
        expect("Reset: tick 0, history empty, positions restored",
               sim.tick() == 0 && sim.history().empty() && sim.position(Robot::Runner) == Cell{2, 0} &&
               sim.cartPosition() == E4 && !sim.cartFrozen() && !sim.hasCore());
        expect("Reset keeps the editable plans", sim.plans().runner == trainingPlan().runner &&
               sim.plans().engineer == trainingPlan().engineer && sim.plans().scout == trainingPlan().scout);
        runToEnd(sim);
        expect("Reset and repeat: identical trace and outcome",
               wholeTrace(sim) == first && sim.result() == ReplayResult::Delivered);
    }

    // ----- Tick limit -----
    {
        Simulation sim(trainingLevel()); // no commands at all
        runToEnd(sim);
        expect("Unfinished run fails after tick 12", sim.result() == ReplayResult::Failed && sim.tick() == 12);
        expect("Cart alternated while nothing froze it", sim.history().size() == 12);
    }

    std::cout << (failures == 0 ? "\nAll Task 3 checks passed.\n" : "\nSome Task 3 checks FAILED.\n");
    return failures == 0 ? 0 : 1;
}
