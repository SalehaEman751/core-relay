// Raylib warm-up: a 5 x 5 practice grid with tile selection and a tick
// counter driven by Step, Run and Pause. Not part of the game; it exercises
// the input and playback pattern used later in main.cpp.

#include "raylib.h"

#include <cmath>
#include <cstdio>

namespace {

constexpr int gridSize = 5;
constexpr int tileSize = 72;
constexpr int boardX = 60;   // board origin (top-left), in pixels
constexpr int boardY = 110;
constexpr float tickSeconds = 0.5f;

bool button(Rectangle r, const char* label, bool active) {
    const Vector2 mouse = GetMousePosition();
    const bool hover = CheckCollisionPointRec(mouse, r);
    DrawRectangleRec(r, active ? SKYBLUE : hover ? LIGHTGRAY : Color{230, 230, 230, 255});
    DrawRectangleLinesEx(r, 2, DARKGRAY);
    const int w = MeasureText(label, 20);
    DrawText(label, static_cast<int>(r.x + (r.width - w) / 2), static_cast<int>(r.y + 10), 20, BLACK);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

} // namespace

int main() {
    InitWindow(960, 640, "Core Relay - Raylib warm-up");
    SetTargetFPS(60);

    int tick = 0;
    bool running = false;
    float timer = 0.0f;
    int selRow = -1, selCol = -1;

    const Rectangle stepBtn{480, 110, 120, 40};
    const Rectangle runBtn{480, 160, 120, 40};
    const Rectangle pauseBtn{480, 210, 120, 40};

    while (!WindowShouldClose()) {
        // ---- Input ----
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            const Vector2 m = GetMousePosition();
            const float bx = m.x - boardX, by = m.y - boardY;           // subtract the board origin
            if (bx >= 0 && by >= 0 && bx < gridSize * tileSize && by < gridSize * tileSize) {
                selCol = static_cast<int>(std::floor(bx / tileSize));   // horizontal -> column
                selRow = static_cast<int>(std::floor(by / tileSize));   // vertical -> row
                std::printf("[%.2fs] select row %d col %d (%c%d)\n", GetTime(), selRow, selCol,
                            'A' + selCol, selRow + 1);
            }
            // Clicks outside the board leave the selection unchanged.
        }

        // ---- Update ----
        if (running) {
            timer += GetFrameTime();
            while (timer >= tickSeconds) {      // one increment per 0.5 s of running time
                timer -= tickSeconds;
                ++tick;
                std::printf("[%.2fs] run tick -> %d\n", GetTime(), tick);
            }
        }

        // ---- Draw ----
        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText("Raylib warm-up", 60, 30, 30, DARKGRAY);
        DrawText(TextFormat("Tick %d", tick), 60, 70, 26, MAROON);

        for (int r = 0; r < gridSize; ++r) {
            for (int c = 0; c < gridSize; ++c) {
                const int x = boardX + c * tileSize, y = boardY + r * tileSize;
                const bool selected = r == selRow && c == selCol;
                DrawRectangle(x, y, tileSize - 2, tileSize - 2, selected ? GOLD : Color{200, 210, 220, 255});
                DrawText(TextFormat("%c%d", 'A' + c, r + 1), x + 6, y + 6, 16, DARKGRAY);
            }
        }

        // Buttons are drawn (and read) after the board so their clicks are separate.
        if (button(stepBtn, "Step", false) && !running) {
            ++tick;
            std::printf("[%.2fs] step tick -> %d\n", GetTime(), tick);
        }
        if (button(runBtn, "Run", running)) {
            running = true;
            std::printf("[%.2fs] run\n", GetTime());
        }
        if (button(pauseBtn, "Pause", !running)) {
            running = false;
            std::printf("[%.2fs] pause at tick %d\n", GetTime(), tick);
        }

        DrawText(running ? "State: running" : "State: paused", 480, 280, 20, DARKGRAY);
        DrawText(selRow < 0 ? "Selected: none" : TextFormat("Selected: %c%d (row %d, col %d)",
                                                            'A' + selCol, selRow + 1, selRow, selCol),
                 480, 310, 20, DARKGRAY);
        DrawText("Step works while paused. Run adds one tick per 0.5 s.", 480, 350, 16, GRAY);
        EndDrawing();
        std::fflush(stdout);
    }

    CloseWindow();
    return 0;
}
