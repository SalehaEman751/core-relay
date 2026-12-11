#include "engine.hpp"

#include <iostream>
#include <sstream>

using namespace relay;

static int failures = 0;

static void expect(const std::string& name, bool condition) {
    if (!condition) ++failures;
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << "\n";
}

static std::string planText(const std::vector<Plans::Command>& plan) {
    std::ostringstream out;
    for (std::size_t i = 0; i < plan.size(); ++i) {
        if (i) out << ", ";
        out << (plan[i] ? cellName(*plan[i]) : std::string("Wait"));
    }
    return out.str();
}

int main() {
    // ----- Planning -----
    {
        Simulation sim(trainingLevel());
        sim.appendRoute(Robot::Engineer, Cell{1, 1}); // B2
        sim.appendWait(Robot::Engineer);
        sim.appendWait(Robot::Engineer);
        sim.appendRoute(Robot::Engineer, Cell{1, 0}); // A2, planned from B2
        sim.appendRoute(Robot::Scout, Cell{3, 1});    // B4
        sim.appendRoute(Robot::Runner, Cell{2, 4});   // E3
        const Plans expected = trainingPlan();
        expect("Training plan built from routes: Engineer " + planText(sim.planOf(Robot::Engineer)),
               sim.planOf(Robot::Engineer) == expected.engineer);
        expect("Training plan built from routes: Scout " + planText(sim.planOf(Robot::Scout)),
               sim.planOf(Robot::Scout) == expected.scout);
        expect("Training plan built from routes: Runner " + planText(sim.planOf(Robot::Runner)),
               sim.planOf(Robot::Runner) == expected.runner);
        expect("plannedEnd ignores Waits (Engineer ends at A2)",
               sim.plannedEnd(Robot::Engineer) == Cell{1, 0});
    }
    {
        Simulation sim(trainingLevel());
        sim.appendRoute(Robot::Scout, Cell{3, 1});
        const auto before = sim.planOf(Robot::Scout);
        PlanResult wall = sim.appendRoute(Robot::Scout, Cell{1, 2}); // C2 wall
        PlanResult outside = sim.appendRoute(Robot::Scout, Cell{9, 9});
        PlanResult same = sim.appendRoute(Robot::Scout, sim.plannedEnd(Robot::Scout));
        expect("Wall waypoint C2 rejected", !wall.ok);
        expect("Out-of-bounds waypoint rejected", !outside.ok);
        expect("Rejected waypoints leave plan intact", sim.planOf(Robot::Scout) == before);
        expect("Selecting current endpoint accepted with zero moves",
               same.ok && sim.planOf(Robot::Scout) == before);
        sim.undoLast(Robot::Scout);
        expect("undoLast removes one command", sim.planOf(Robot::Scout).empty());
        expect("undoLast on empty list returns false", !sim.undoLast(Robot::Scout));
    }

    // ----- Queues copy the plan -----
    {
        Simulation sim(trainingLevel());
        sim.setPlans(trainingPlan());
        sim.startRun();
        sim.planOf(Robot::Runner).clear(); // editing after the run starts
        expect("startRun copies the lists (queue unaffected by later edits)",
               sim.queue(Robot::Runner).size() == 4);
    }

    // ----- Queue table -----
    {
        Simulation sim(trainingLevel());
        sim.setPlans(trainingPlan());
        sim.startRun();

        ActionReport blocked = sim.executeFront(Robot::Runner); // A3 -> B3 legal
        expect("Legal Move: Runner moves to B3", blocked.kind == ActionKind::Moved &&
               sim.position(Robot::Runner) == Cell{2, 1} && sim.queue(Robot::Runner).size() == 3);

        blocked = sim.executeFront(Robot::Runner); // B3 -> C3: gate closed
        expect("Blocked Move: closed gate recorded", blocked.kind == ActionKind::Blocked &&
               blocked.reason == "closed gate");
        expect("Blocked Move stays at the front of the queue",
               sim.queue(Robot::Runner).size() == 3 &&
               *sim.queue(Robot::Runner).front() == Cell{2, 2} &&
               sim.position(Robot::Runner) == Cell{2, 1});

        ActionReport eng = sim.executeFront(Robot::Engineer); // B2, opens gate
        expect("Engineer on plate opens the gate", eng.kind == ActionKind::Moved && sim.gateOpen());

        ActionReport retry = sim.executeFront(Robot::Runner);
        expect("Retry succeeds once the gate is open", retry.kind == ActionKind::Moved &&
               sim.position(Robot::Runner) == Cell{2, 2});

        ActionReport wait = sim.executeFront(Robot::Engineer);
        expect("Wait: stays one tick and is removed", wait.kind == ActionKind::Waited &&
               sim.position(Robot::Engineer) == Cell{1, 1} && sim.queue(Robot::Engineer).size() == 2);

        sim.executeFront(Robot::Engineer); // second Wait
        sim.executeFront(Robot::Engineer); // A2: leaves plate
        expect("Leaving the plate closes the gate at once", !sim.gateOpen());

        ActionReport idle = sim.executeFront(Robot::Engineer);
        expect("Empty queue: robot stays and queue stays empty",
               idle.kind == ActionKind::Idle && sim.queue(Robot::Engineer).empty() &&
               sim.position(Robot::Engineer) == Cell{1, 0});
    }

    // ----- Occupied, wall, tile effects -----
    {
        Simulation sim(trainingLevel());
        sim.appendRoute(Robot::Scout, Cell{2, 0}); // A3 is where the Runner starts
        sim.startRun();
        ActionReport r = sim.executeFront(Robot::Scout);
        expect("Occupied tile blocks entry", r.kind == ActionKind::Blocked &&
               r.reason == "occupied by Runner" && sim.queue(Robot::Scout).size() == 1);
    }
    {
        Simulation sim(trainingLevel());
        sim.appendRoute(Robot::Scout, Cell{3, 1});            // B4 (switch)
        sim.planOf(Robot::Scout).push_back(Cell{3, 2});       // C4 is a wall; bypasses planning
        sim.startRun();
        sim.executeFront(Robot::Scout);
        expect("Scout entering the switch freezes the cart", sim.cartFrozen());
        ActionReport r = sim.executeFront(Robot::Scout);
        expect("Wall blocks entry during execution", r.kind == ActionKind::Blocked && r.reason == "wall");
    }
    {
        Simulation sim(trainingLevel());
        sim.setPlans(trainingPlan());
        sim.startRun();
        sim.executeFront(Robot::Engineer); // open the gate
        sim.executeFront(Robot::Runner);   // B3
        sim.executeFront(Robot::Runner);   // C3 (gate)
        sim.executeFront(Robot::Runner);   // D3 (core)
        expect("Entering the core tile collects the core", sim.hasCore() && !sim.delivered());
        sim.executeFront(Robot::Runner);   // E3 (exit)
        expect("Reaching the exit with the core delivers it", sim.delivered());
    }

    std::cout << (failures == 0 ? "\nAll Task 2 checks passed.\n" : "\nSome Task 2 checks FAILED.\n");
    return failures == 0 ? 0 : 1;
}
