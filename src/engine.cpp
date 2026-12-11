#include "engine.hpp"

#include <algorithm>
#include <queue>

namespace relay {

int levelRows(const Level& level) { return static_cast<int>(level.terrain.size()); }

int levelCols(const Level& level) {
    return level.terrain.empty() ? 0 : static_cast<int>(level.terrain[0].size());
}

bool inBounds(const Level& level, Cell c) {
    return c.row >= 0 && c.row < levelRows(level) && c.col >= 0 && c.col < levelCols(level);
}

bool isWall(const Level& level, Cell c) {
    return level.terrain[c.row][c.col] == '#';
}

std::string cellName(Cell c) {
    return std::string(1, static_cast<char>('A' + c.col)) + std::to_string(c.row + 1);
}

std::optional<std::vector<Cell>> findPath(
    const Level& level, Cell start, Cell goal, std::optional<Cell> blocked) {
    auto open = [&](Cell c) {
        if (!inBounds(level, c)) return false;
        if (isWall(level, c)) return false;
        if (blocked && *blocked == c) return false;
        return true;
    };

    // Reject bad endpoints without producing a route.
    if (!open(start) || !open(goal)) return std::nullopt;
    if (start == goal) return std::vector<Cell>{};

    const int rows = levelRows(level);
    const int cols = levelCols(level);
    std::vector<std::vector<bool>> visited(rows, std::vector<bool>(cols, false));
    std::vector<std::vector<Cell>> parent(rows, std::vector<Cell>(cols, Cell{-1, -1}));

    // Up, right, down, left.
    const int dr[4] = {-1, 0, 1, 0};
    const int dc[4] = {0, 1, 0, -1};

    std::queue<Cell> frontier;
    visited[start.row][start.col] = true; // mark when enqueuing
    frontier.push(start);

    bool found = false;
    while (!frontier.empty()) {
        Cell current = frontier.front();
        frontier.pop();
        if (current == goal) {
            found = true;
            break;
        }
        for (int d = 0; d < 4; ++d) {
            Cell next{current.row + dr[d], current.col + dc[d]};
            if (!open(next) || visited[next.row][next.col]) continue;
            visited[next.row][next.col] = true;
            parent[next.row][next.col] = current;
            frontier.push(next);
        }
    }
    if (!found) return std::nullopt;

    // Follow parents backward from the goal, then reverse. Start is omitted.
    std::vector<Cell> route;
    for (Cell c = goal; !(c == start); c = parent[c.row][c.col]) {
        route.push_back(c);
    }
    std::reverse(route.begin(), route.end());
    return route;
}

} // namespace relay
