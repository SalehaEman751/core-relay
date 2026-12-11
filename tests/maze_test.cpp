#include "engine.hpp"
#include "maze.hpp"

#include <iostream>
#include <set>

using namespace relay;

static int failures = 0;

static void expect(const std::string& name, bool condition) {
    if (!condition) ++failures;
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << "\n";
}

// Structural rules every generated maze must satisfy.
static bool wellFormed(const Maze& m) {
    if (static_cast<int>(m.terrain.size()) != mazeSize) return false;
    int rooms = 0, passages = 0, pillars = 0;
    for (int r = 0; r < mazeSize; ++r) {
        if (static_cast<int>(m.terrain[r].size()) != mazeSize) return false;
        for (int c = 0; c < mazeSize; ++c) {
            const bool border = r == 0 || c == 0 || r == mazeSize - 1 || c == mazeSize - 1;
            const char tile = m.terrain[r][c];
            if (border && tile != '#') return false;               // outer border intact
            if (r % 2 == 1 && c % 2 == 1) { rooms += tile == '.'; }       // odd/odd = room
            else if (r % 2 == 0 && c % 2 == 0) { pillars += tile == '.'; } // even/even stay walls
            else if (!border) { passages += tile == '.'; }                 // between two rooms
        }
    }
    return rooms == 9 && passages == 8 && pillars == 0;
}

int main() {
    // A visible sample for the report. The same seed must print the same maze on any PC.
    {
        std::mt19937 rng(42);
        Maze m = generateMaze(rng);
        std::cout << "Seed 42 maze:\n" << mazeToText(m.terrain)
                  << "rooms=" << m.check.visitedRooms << " passages=" << m.check.carvedPassages
                  << " reachable floor=" << m.check.reachableFloor << "\n\n";
    }

    bool allWellFormed = true, allVerified = true;
    for (unsigned seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        Maze m = generateMaze(rng);
        allWellFormed = allWellFormed && wellFormed(m);
        allVerified = allVerified && m.check.ok();
    }
    expect("500 seeds: 7x7, intact border, 9 rooms, 8 passages, no carved pillars", allWellFormed);
    expect("500 seeds: counts 9 rooms, 8 passages, 17 floor tiles reachable by BFS", allVerified);

    {
        std::mt19937 a(2026), b(2026);
        expect("Same seed gives the same maze", generateMaze(a).terrain == generateMaze(b).terrain);
    }
    {
        std::set<std::vector<std::string>> distinct;
        for (unsigned seed = 0; seed < 100; ++seed) {
            std::mt19937 rng(seed);
            distinct.insert(generateMaze(rng).terrain);
        }
        // A 3 x 3 room grid only allows a small family of DFS mazes, so repeats are normal.
        expect("Different seeds give varied mazes (" + std::to_string(distinct.size()) + " distinct of 100)",
               distinct.size() >= 5);
    }
    {
        // One generator reused across attempts: successive mazes differ and replay identically.
        std::mt19937 first(7), second(7);
        std::vector<std::vector<std::string>> run1, run2;
        for (int i = 0; i < 10; ++i) { run1.push_back(generateMaze(first).terrain); }
        for (int i = 0; i < 10; ++i) { run2.push_back(generateMaze(second).terrain); }
        std::set<std::vector<std::string>> distinct(run1.begin(), run1.end());
        expect("Reusing one generator yields new mazes each attempt", distinct.size() > 1);
        expect("A seed reproduces the whole attempt sequence", run1 == run2);
    }
    {
        Level boardOnly{};
        // The seed 42 maze printed above.
        boardOnly.terrain = {"#######", "#...#.#", "###.#.#", "#.#.#.#", "#.#.#.#", "#.....#", "#######"};
        expect("reachableCells counts a known maze (17 tiles)",
               reachableCells(boardOnly, Cell{1, 1}).size() == 17);
        expect("reachableCells with D4 blocked reaches only 4 tiles",
               reachableCells(boardOnly, Cell{1, 1}, Cell{3, 3}).size() == 4);
        expect("reachableCells from a wall is empty", reachableCells(boardOnly, Cell{0, 0}).empty());
    }

    std::cout << (failures == 0 ? "\nAll Task 5 checks passed.\n" : "\nSome Task 5 checks FAILED.\n");
    return failures == 0 ? 0 : 1;
}
