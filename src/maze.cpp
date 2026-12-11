#include "maze.hpp"

#include "engine.hpp"

namespace relay {

Maze generateMaze(std::mt19937& rng) {
    Maze maze;
    maze.terrain.assign(mazeSize, std::string(mazeSize, '#')); // grid of walls

    std::vector<std::vector<bool>> visited(mazeSize, std::vector<bool>(mazeSize, false));
    std::vector<Cell> stack; // explicit stack, no recursion

    // 1. Carve room (1, 1), mark it visited, push it.
    maze.terrain[1][1] = '.';
    visited[1][1] = true;
    maze.check.visitedRooms = 1;
    stack.push_back(Cell{1, 1});

    // Up, right, down, left; each step skips over one wall tile.
    const int dr[4] = {-2, 0, 2, 0};
    const int dc[4] = {0, 2, 0, -2};

    while (!stack.empty()) {
        const Cell top = stack.back(); // 2. inspect the top room

        std::vector<int> candidates; // directions leading to an unvisited room
        for (int d = 0; d < 4; ++d) {
            const int r = top.row + dr[d];
            const int c = top.col + dc[d];
            // Rooms only exist at 1, 3, 5; this keeps the outer border intact.
            if (r < 1 || r > mazeSize - 2 || c < 1 || c > mazeSize - 2) continue;
            if (!visited[r][c]) candidates.push_back(d);
        }

        if (!candidates.empty()) {
            // 3. Choose one at random. rng() % n (not uniform_int_distribution) gives
            //    the same maze for the same seed on every compiler.
            const int d = candidates[rng() % candidates.size()];
            const int r = top.row + dr[d];
            const int c = top.col + dc[d];
            maze.terrain[top.row + dr[d] / 2][top.col + dc[d] / 2] = '.'; // intervening wall
            maze.terrain[r][c] = '.';                                      // destination room
            visited[r][c] = true;
            ++maze.check.carvedPassages;
            ++maze.check.visitedRooms;
            stack.push_back(Cell{r, c});
        } else {
            stack.pop_back(); // dead end: backtrack
        }
    }

    // 4. Verify before any objects are placed: count floor tiles reachable by BFS.
    Level boardOnly{};
    boardOnly.terrain = maze.terrain;
    maze.check.reachableFloor = static_cast<int>(reachableCells(boardOnly, Cell{1, 1}).size());
    return maze;
}

std::string mazeToText(const std::vector<std::string>& terrain) {
    std::string text;
    for (const std::string& row : terrain) text += row + "\n";
    return text;
}

} // namespace relay
