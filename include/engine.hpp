#pragma once

#include "relay_support.hpp"

#include <optional>
#include <string>
#include <vector>

namespace relay {

// Terrain lives in Level::terrain ('#' wall, '.' walkable).
// Robots, gate, plate, switch, core, exit and cart are stored as separate Cells
// in Level, so a plate/switch/exit stays visible after a robot leaves it.

int levelRows(const Level& level);
int levelCols(const Level& level);

bool inBounds(const Level& level, Cell c);
bool isWall(const Level& level, Cell c);

// "A3" style name for printing (column letter + 1-based row).
std::string cellName(Cell c);

// Task 1: BFS route from start to goal.
// - Neighbor order: up, right, down, left.
// - Cells are marked visited when enqueued; parents are recorded.
// - The returned route OMITS the start tile and INCLUDES the goal.
// - Planning goes through the gate and ignores robots/cart.
// - Returns an empty vector if start == goal (zero moves).
// - Returns std::nullopt for a wall, out-of-bounds cell, or unreachable goal.
// - 'blocked' optionally treats one extra cell as a wall (used in Task 6
//   to block the gate).
std::optional<std::vector<Cell>> findPath(
    const Level& level, Cell start, Cell goal,
    std::optional<Cell> blocked = std::nullopt);

} // namespace relay
