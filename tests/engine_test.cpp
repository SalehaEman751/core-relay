#include "engine.hpp"

#include <iostream>

using namespace relay;

static int failures = 0;

static std::string routeText(const std::optional<std::vector<Cell>>& route) {
    if (!route) return "REJECTED";
    if (route->empty()) return "(no moves)";
    std::string text;
    for (std::size_t i = 0; i < route->size(); ++i) {
        if (i) text += ", ";
        text += cellName((*route)[i]);
    }
    return text;
}

static void check(const std::string& name, const std::string& expected,
                  const std::optional<std::vector<Cell>>& route) {
    const std::string actual = routeText(route);
    const bool ok = actual == expected;
    if (!ok) ++failures;
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n"
              << "       expected: " << expected << "\n"
              << "       actual:   " << actual << "\n";
}

int main() {
    const Level level = trainingLevel();
    const Cell A3{2, 0};
    const Cell E3{2, 4};

    // Checkpoint: A3 -> E3 must be B3, C3, D3, E3 even though the gate starts closed.
    check("A3 -> E3 (checkpoint)", "B3, C3, D3, E3", findPath(level, A3, E3));
    check("A2 -> E3 through the gate", "B2, B3, C3, D3, E3", findPath(level, Cell{1, 0}, E3));
    check("Select current endpoint adds zero moves", "(no moves)", findPath(level, A3, A3));
    check("Wall target C2 rejected", "REJECTED", findPath(level, A3, Cell{1, 2}));
    check("Out-of-bounds target rejected", "REJECTED", findPath(level, A3, Cell{9, 9}));
    check("Negative target rejected", "REJECTED", findPath(level, A3, Cell{-1, 0}));
    check("Gate blocked: D3 unreachable", "REJECTED", findPath(level, A3, Cell{2, 3}, level.gate));
    check("Gate blocked: switch B4 still reachable", "B3, B4",
          findPath(level, A3, level.switchTile, level.gate));

    std::cout << (failures == 0 ? "\nAll Task 1 checks passed.\n"
                                : "\nSome Task 1 checks FAILED.\n");
    return failures == 0 ? 0 : 1;
}
