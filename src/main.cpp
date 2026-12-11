// Core Relay - raylib interface (Tasks 7-9).
// All mission rules live in the shared simulation (engine.hpp); this file only
// reads input, calls the simulation and draws its state.

#include "raylib.h"

#include "engine.hpp"
#include "generator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

using namespace relay;

namespace {

// ---------------------------------------------------------------------------
// Layout and colours
// ---------------------------------------------------------------------------

constexpr int screenW = 1280;
constexpr int screenH = 780;
constexpr int boardX = 50;      // board origin (top-left of tile A1)
constexpr int boardY = 110;
constexpr int boardMax = 600;   // the board is scaled to fit this square
constexpr int panelX = 700;

const Color wallColor{60, 64, 72, 255};
const Color floorColor{226, 230, 236, 255};
const Color plateColor{240, 200, 60, 255};
const Color switchColor{170, 120, 220, 255};
const Color exitColor{90, 190, 110, 255};
const Color coreColor{255, 140, 30, 255};
const Color gateClosedColor{140, 80, 40, 255};
const Color gateOpenColor{90, 190, 110, 255};
const Color cartColor{70, 110, 160, 255};
const Color cartFrozenColor{150, 210, 245, 255};
const Color robotColors[robotCount] = {
    {220, 120, 30, 255},   // Engineer
    {60, 140, 220, 255},   // Scout
    {200, 50, 70, 255},    // Runner
};
const char* robotLetters[robotCount] = {"E", "S", "R"};

// ---------------------------------------------------------------------------
// Application state (no mission rules here)
// ---------------------------------------------------------------------------

struct App {
    Simulation sim{trainingLevel()};
    std::string levelName = "Training map (5 x 5)";
    bool generated = false;
    GenerationResult generation;     // last accepted generation (when generated)
    std::string seedText = "2026";
    bool seedFocused = false;
    bool forceReject = false;        // tests the exhaustion branch of Task 6
    std::string levelMessage = "Fixed training map loaded.";
};

int tileSize(const Level& lv) {
    return std::min(boardMax / levelCols(lv), boardMax / levelRows(lv));
}

Rectangle tileRect(const Level& lv, Cell c) {
    const float t = static_cast<float>(tileSize(lv));
    return {boardX + c.col * t, boardY + c.row * t, t, t};
}

Vector2 tileCenter(const Level& lv, Cell c) {
    const Rectangle r = tileRect(lv, c);
    return {r.x + r.width / 2, r.y + r.height / 2};
}

void centeredText(const char* text, Vector2 center, int size, Color color) {
    const int w = MeasureText(text, size);
    DrawText(text, static_cast<int>(center.x) - w / 2, static_cast<int>(center.y) - size / 2, size, color);
}

bool button(Rectangle r, const char* label, bool enabled = true, bool active = false) {
    const bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), r);
    Color fill = !enabled ? Color{235, 235, 235, 255}
               : active   ? SKYBLUE
               : hover    ? Color{205, 215, 228, 255}
                          : Color{225, 228, 234, 255};
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, 1.5f, enabled ? DARKGRAY : LIGHTGRAY);
    const int w = MeasureText(label, 18);
    DrawText(label, static_cast<int>(r.x + (r.width - w) / 2), static_cast<int>(r.y + r.height / 2 - 9), 18,
             enabled ? BLACK : GRAY);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// ---------------------------------------------------------------------------
// Level loading
// ---------------------------------------------------------------------------

void loadFixed(App& app, const std::string& message) {
    app.sim = Simulation(trainingLevel()); // switching levels clears the old plans
    app.levelName = "Training map (5 x 5)";
    app.generated = false;
    app.levelMessage = message;
}

void loadGenerated(App& app) {
    const std::uint32_t seed = static_cast<std::uint32_t>(std::strtoul(app.seedText.c_str(), nullptr, 10));
    GenerationResult g = generateMission(seed, maxGenerationAttempts, app.forceReject);
    std::printf("%s", describeGeneration(g).c_str());
    if (!g.ok) {
        loadFixed(app, "Generation FAILED for seed " + std::to_string(seed) + " after " +
                           std::to_string(g.attempts.size()) + " attempts. Fixed map loaded.");
        return;
    }
    app.sim = Simulation(g.level);
    app.generation = g;
    app.generated = true;
    app.levelName = "Generated maze (7 x 7) - seed " + std::to_string(seed);
    app.levelMessage = "Seed " + std::to_string(seed) + " accepted on attempt " +
                       std::to_string(g.acceptedAttempt) + ". Maze: " +
                       std::to_string(g.check.visitedRooms) + " rooms, " +
                       std::to_string(g.check.carvedPassages) + " passages, " +
                       std::to_string(g.check.reachableFloor) + " floor tiles.";
}

// ---------------------------------------------------------------------------
// Drawing the game state (Task 7)
// ---------------------------------------------------------------------------

void drawBoard(const App& app) {
    const Simulation& sim = app.sim;
    const Level& lv = sim.level();
    const int t = tileSize(lv);
    const int label = std::max(12, t / 6);

    // Coordinate labels: column letters and 1-based row numbers.
    for (int c = 0; c < levelCols(lv); ++c)
        centeredText(TextFormat("%c", 'A' + c), {boardX + c * t + t / 2.0f, boardY - 16.0f}, 18, DARKGRAY);
    for (int r = 0; r < levelRows(lv); ++r)
        centeredText(TextFormat("%d", r + 1), {boardX - 18.0f, boardY + r * t + t / 2.0f}, 18, DARKGRAY);

    // Terrain first, then objectives on top, so a plate, switch or exit stays visible.
    for (int r = 0; r < levelRows(lv); ++r) {
        for (int c = 0; c < levelCols(lv); ++c) {
            const Rectangle rect = tileRect(lv, {r, c});
            DrawRectangleRec(rect, isWall(lv, {r, c}) ? wallColor : floorColor);
            DrawRectangleLinesEx(rect, 1, Color{180, 186, 196, 255});
        }
    }

    auto marker = [&](Cell c, Color color, const char* text) {
        Rectangle r = tileRect(lv, c);
        const float inset = t * 0.08f;
        r = {r.x + inset, r.y + inset, r.width - 2 * inset, r.height - 2 * inset};
        DrawRectangleRec(r, Fade(color, 0.55f));
        DrawRectangleLinesEx(r, 2, color);
        DrawText(text, static_cast<int>(r.x + 4), static_cast<int>(r.y + r.height - label - 3), label, BLACK);
    };

    marker(lv.plate, plateColor, "Plate");
    marker(lv.switchTile, switchColor, "Switch");
    marker(lv.exit, exitColor, "Exit");
    marker(lv.cartParking, Color{150, 160, 175, 255}, "Park");

    // Gate: solid bars when closed, an open outline when open.
    {
        const Rectangle r = tileRect(lv, lv.gate);
        if (sim.gateOpen()) {
            DrawRectangleLinesEx({r.x + 4, r.y + 4, r.width - 8, r.height - 8}, 3, gateOpenColor);
            DrawText("Gate open", static_cast<int>(r.x + 6), static_cast<int>(r.y + 5), label, DARKGREEN);
        } else {
            for (int i = 1; i <= 4; ++i) {
                const float x = r.x + r.width * i / 5.0f;
                DrawRectangle(static_cast<int>(x - 3), static_cast<int>(r.y + 3), 6, static_cast<int>(r.height - 6),
                              gateClosedColor);
            }
            DrawText("Gate shut", static_cast<int>(r.x + 6), static_cast<int>(r.y + 5), label, BLACK);
        }
    }

    // Core on the floor until the Runner collects it.
    if (!sim.hasCore()) {
        const Vector2 c = tileCenter(lv, lv.core);
        DrawPoly(c, 4, t * 0.22f, 0, coreColor);
        DrawText("Core", static_cast<int>(c.x - t * 0.4f), static_cast<int>(c.y + t * 0.22f), label, BLACK);
    }

    // Cart: blue when moving, icy with "FROZEN" when the switch has stopped it.
    {
        const Rectangle r = tileRect(lv, sim.cartPosition());
        const Rectangle body{r.x + t * 0.18f, r.y + t * 0.3f, t * 0.64f, t * 0.4f};
        DrawRectangleRounded(body, 0.3f, 6, sim.cartFrozen() ? cartFrozenColor : cartColor);
        DrawRectangleRoundedLinesEx(body, 0.3f, 6, 2, DARKBLUE);
        centeredText(sim.cartFrozen() ? "FROZEN" : "CART", {body.x + body.width / 2, body.y + body.height / 2},
                     label, sim.cartFrozen() ? DARKBLUE : WHITE);
    }

    // Robots: labelled circles. The Runner shows an orange ring while carrying the core.
    for (int i = 0; i < robotCount; ++i) {
        const Robot rb = static_cast<Robot>(i);
        const Vector2 c = tileCenter(lv, sim.position(rb));
        const float radius = t * 0.3f;
        if (rb == Robot::Runner && sim.hasCore()) {
            DrawCircleV(c, radius + 7, coreColor);
        }
        DrawCircleV(c, radius, robotColors[i]);
        DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), radius, BLACK);
        centeredText(robotLetters[i], c, static_cast<int>(radius), WHITE);
    }
}

std::string outcomeText(const Simulation& sim) {
    if (sim.result() == ReplayResult::Delivered) return TextFormat("DELIVERED on tick %d", sim.tick());
    if (sim.result() == ReplayResult::Failed) return "FAILED - core not delivered by tick 12";
    return "In progress";
}

void drawStatus(const App& app) {
    const Simulation& sim = app.sim;
    const Level& lv = sim.level();
    DrawText("Core Relay", boardX, 18, 32, DARKGRAY);
    DrawText(app.levelName.c_str(), boardX, 58, 20, GRAY);

    DrawText(TextFormat("Tick %d / %d", sim.tick(), tickLimit), panelX, 18, 30, MAROON);
    Color oc = sim.result() == ReplayResult::Delivered ? DARKGREEN
             : sim.result() == ReplayResult::Failed    ? RED
                                                       : DARKGRAY;
    DrawText(outcomeText(sim).c_str(), panelX, 56, 20, oc);

    const int y = boardY + tileSize(lv) * levelRows(lv) + 16;
    const std::string cart = sim.cartFrozen() ? "frozen at " + cellName(sim.cartPosition())
                                              : "moving (now at " + cellName(sim.cartPosition()) + ")";
    const std::string core = sim.delivered() ? "delivered"
                           : sim.hasCore()   ? "carried by the Runner"
                                             : "waiting at " + cellName(lv.core);
    DrawText(TextFormat("Gate: %s   |   Cart: %s   |   Core: %s", sim.gateOpen() ? "OPEN" : "closed", cart.c_str(),
                        core.c_str()),
             boardX, y, 18, DARKGRAY);
}

void drawLevelControls(App& app) {
    DrawText("Level", panelX, 92, 18, GRAY);
    if (button({panelX, 112, 140, 36}, "Fixed map")) loadFixed(app, "Fixed training map loaded.");
    if (button({panelX + 150, 112, 120, 36}, "Generate")) loadGenerated(app);

    // Seed box: click to focus, type digits.
    const Rectangle box{panelX + 280, 112, 150, 36};
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) app.seedFocused = CheckCollisionPointRec(GetMousePosition(), box);
    if (app.seedFocused) {
        for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed())
            if (ch >= '0' && ch <= '9' && app.seedText.size() < 9) app.seedText += static_cast<char>(ch);
        if (IsKeyPressed(KEY_BACKSPACE) && !app.seedText.empty()) app.seedText.pop_back();
        if (IsKeyPressed(KEY_ENTER)) loadGenerated(app);
    }
    DrawRectangleRec(box, WHITE);
    DrawRectangleLinesEx(box, app.seedFocused ? 2.5f : 1.5f, app.seedFocused ? BLUE : DARKGRAY);
    DrawText(("Seed: " + app.seedText + (app.seedFocused ? "_" : "")).c_str(), static_cast<int>(box.x + 8), 121, 18,
             BLACK);

    if (button({panelX + 440, 112, 130, 36}, app.forceReject ? "Reject: ON" : "Reject: off", true, app.forceReject))
        app.forceReject = !app.forceReject;

    DrawText(app.levelMessage.c_str(), panelX, 156, 16,
             app.levelMessage.find("FAILED") != std::string::npos ? RED : DARKGRAY);
}

} // namespace

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(screenW, screenH, "Core Relay");
    SetTargetFPS(60);

    App app;

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(RAYWHITE);
        drawBoard(app);
        drawStatus(app);
        drawLevelControls(app);
        EndDrawing();
        std::fflush(stdout);
    }

    CloseWindow();
    return 0;
}
