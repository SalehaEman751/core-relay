#pragma once

#include "engine.hpp"

#include <string>

namespace relay {

// "Queue fronts: Engineer Wait, Scout -, Runner C3" - printed after every tick
// by both the console comparison and the raylib window (Task 10).
inline std::string queueFrontsText(const Simulation& sim) {
    std::string text = "  Queue fronts:";
    for (int i = 0; i < robotCount; ++i) {
        const Robot r = static_cast<Robot>(i);
        const auto& q = sim.queue(r);
        text += std::string(i ? ", " : " ") + robotName(r) + " " +
                (q.empty() ? "-" : q.front() ? cellName(*q.front()) : "Wait");
    }
    return text + "\n";
}

} // namespace relay
