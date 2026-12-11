#pragma once

#include "relay_support.hpp"

#include <random>
#include <string>
#include <vector>

namespace relay {

inline constexpr int mazeSize = 7; // 7 x 7 grid, rooms at odd row and odd column

// Counts gathered while carving and verified before objects are placed.
struct MazeCheck {
    int visitedRooms = 0;      // expected 9
    int carvedPassages = 0;    // expected 8
    int reachableFloor = 0;    // expected 17, counted by BFS from room (1, 1)
    bool ok() const { return visitedRooms == 9 && carvedPassages == 8 && reachableFloor == 17; }
};

struct Maze {
    std::vector<std::string> terrain; // '#' wall, '.' floor; 7 strings of 7 characters
    MazeCheck check;
};

// Task 5: carve a maze with iterative randomized DFS (explicit stack).
// The caller owns the std::mt19937 (seeded from user input) and passes the
// same generator to every attempt, so a seed reproduces the whole sequence.
Maze generateMaze(std::mt19937& rng);

// "#.#" picture of a maze, one row per line (for console output).
std::string mazeToText(const std::vector<std::string>& terrain);

} // namespace relay
