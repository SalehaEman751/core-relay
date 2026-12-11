// Core Relay - raylib interface (Tasks 7-9).
// All mission rules live in the shared simulation (engine.hpp); this file only
// reads input, calls the simulation and draws its state.

#include "raylib.h"

#include "engine.hpp"
#include "generator.hpp"
#include "trace.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <optional>
#include <string>
#include <utility>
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

    // Task 8: planning
    std::optional<Robot> selected;
    std::string planMessage = "Click a robot, then click a destination tile.";
    bool planMessageIsError = false;

    // Task 9: playback
    bool runStarted = false;          // queues built; plans locked until Reset
    bool running = false;             // Run (true) or Pause/Step (false)
    float timer = 0.0f;               // running time not yet turned into ticks
    std::optional<TickReport> lastTick;
    std::deque<std::pair<std::string, bool>> events; // text, is-problem
};

constexpr float tickSeconds = 0.5f;
constexpr std::size_t maxEvents = 11;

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

void setPlanMessage(App& app, const std::string& text, bool error);

void resetPlayback(App& app) {
    app.runStarted = false;
    app.running = false;
    app.timer = 0.0f;
    app.lastTick.reset();
    app.events.clear();
}

void loadFixed(App& app, const std::string& message) {
    resetPlayback(app);
    app.sim = Simulation(trainingLevel()); // switching levels clears the old plans
    app.levelName = "Training map (5 x 5)";
    app.generated = false;
    app.levelMessage = message;
    app.selected.reset();
    setPlanMessage(app, "New level: click a robot, then a destination tile.", false);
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
    resetPlayback(app);
    app.sim = Simulation(g.level);
    app.generation = g;
    app.generated = true;
    app.selected.reset();
    setPlanMessage(app, "New level: click a robot, then a destination tile.", false);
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

}

// Robots: labelled circles. The Runner shows an orange ring while carrying the core.
// Drawn after the planned routes so the lines pass underneath.
void drawRobots(const App& app) {
    const Simulation& sim = app.sim;
    const Level& lv = sim.level();
    const int t = tileSize(lv);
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


// ---------------------------------------------------------------------------
// Planning with the mouse (Task 8)
// ---------------------------------------------------------------------------

// Pixel -> cell. Empty when the click is outside the board.
std::optional<Cell> cellAt(const Level& lv, Vector2 p) {
    const float t = static_cast<float>(tileSize(lv));
    const float x = p.x - boardX;   // subtract the board origin
    const float y = p.y - boardY;
    if (x < 0 || y < 0 || x >= t * levelCols(lv) || y >= t * levelRows(lv)) return std::nullopt;
    // Divide by the tile size and round down: horizontal -> column, vertical -> row.
    return Cell{static_cast<int>(std::floor(y / t)), static_cast<int>(std::floor(x / t))};
}

std::optional<Robot> robotAt(const Simulation& sim, Cell c) {
    for (int i = 0; i < robotCount; ++i)
        if (sim.position(static_cast<Robot>(i)) == c) return static_cast<Robot>(i);
    return std::nullopt;
}

void setPlanMessage(App& app, const std::string& text, bool error) {
    app.planMessage = text;
    app.planMessageIsError = error;
}

bool canEditPlans(const App& app);

void handleBoardClick(App& app) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;
    const std::optional<Cell> cell = cellAt(app.sim.level(), GetMousePosition());
    if (!cell) return; // outside the board: ignore

    const std::optional<Robot> hit = robotAt(app.sim, *cell);
    const bool forceDestination = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    // Clicking a robot selects it. Clicking the selected robot's own tile (or
    // Shift-clicking) is treated as a destination instead.
    if (hit && !forceDestination && (!app.selected || *hit != *app.selected)) {
        app.selected = hit;
        setPlanMessage(app, std::string(robotName(*hit)) + " selected. Click a destination tile.", false);
        return;
    }
    if (!app.selected) {
        setPlanMessage(app, "Select a robot first.", true);
        return;
    }
    if (!canEditPlans(app)) {
        setPlanMessage(app, "Plans are locked during a run. Press Reset to edit.", true);
        return;
    }
    const Robot r = *app.selected;
    const std::size_t before = app.sim.planOf(r).size();
    const Cell from = app.sim.plannedEnd(r);
    const PlanResult res = app.sim.appendRoute(r, *cell);
    if (!res.ok) {
        setPlanMessage(app, std::string(robotName(r)) + ": " + res.message + " - plan unchanged.", true);
        std::printf("Plan %s -> %s rejected: %s\n", robotName(r), cellName(*cell).c_str(), res.message.c_str());
        return;
    }
    const std::size_t added = app.sim.planOf(r).size() - before;
    setPlanMessage(app, std::string(robotName(r)) + ": " + std::to_string(added) + " move(s) " + cellName(from) +
                            " -> " + cellName(*cell) + ".", false);
    std::printf("Plan %s: %s\n", robotName(r), planToText(app.sim.planOf(r)).c_str());
}

void loadPlan(App& app, const Plans& plans, const std::string& name) {
    app.sim.setPlans(plans);
    setPlanMessage(app, name + " loaded.", false);
}

void drawPlanControls(App& app) {
    const bool editable = canEditPlans(app);
    const bool hasSel = app.selected.has_value();
    DrawText("Plan", panelX, 180, 18, GRAY);
    const float y = 200;
    if ((button({panelX, y, 80, 34}, "Wait", editable && hasSel) || (!app.seedFocused && IsKeyPressed(KEY_W) && editable && hasSel))) {
        app.sim.appendWait(*app.selected);
        setPlanMessage(app, std::string(robotName(*app.selected)) + ": Wait appended.", false);
    }
    if (button({panelX + 88, y, 80, 34}, "Undo", editable && hasSel)) {
        if (!app.sim.undoLast(*app.selected)) setPlanMessage(app, "Nothing to undo.", true);
    }
    if (button({panelX + 176, y, 110, 34}, "Clear Plan", editable && hasSel)) {
        app.sim.clearPlan(*app.selected); // only the selected robot's list
        setPlanMessage(app, std::string(robotName(*app.selected)) + " plan cleared.", false);
    }
    if (app.generated) {
        if (button({panelX + 294, y, 150, 34}, "Verified plan", editable))
            loadPlan(app, app.generation.winningPlan, "Generator's verified plan");
    } else {
        if (button({panelX + 294, y, 130, 34}, "Manual plan", editable)) loadPlan(app, trainingPlan(), "Manual plan");
        if (button({panelX + 432, y, 130, 34}, "Broken plan", editable)) {
            Plans broken = trainingPlan();
            broken.engineer = {Cell{1, 1}, Cell{1, 0}}; // both Engineer waits removed
            loadPlan(app, broken, "Broken plan (no Engineer waits)");
        }
    }
    for (int i = 0; i < robotCount; ++i)
        if (!app.seedFocused && IsKeyPressed(KEY_ONE + i)) app.selected = static_cast<Robot>(i);

    DrawText(app.planMessage.c_str(), panelX, 242, 16, app.planMessageIsError ? RED : DARKGRAY);
}

void drawRoutes(const App& app) {
    const Simulation& sim = app.sim;
    const Level& lv = sim.level();
    const float t = static_cast<float>(tileSize(lv));
    for (int i = 0; i < robotCount; ++i) {
        const Robot rb = static_cast<Robot>(i);
        const bool sel = app.selected && *app.selected == rb;
        const Vector2 offset{(i - 1) * t * 0.09f, (i - 1) * t * 0.09f}; // keep overlapping routes apart
        const Color col = Fade(robotColors[i], sel ? 0.95f : 0.5f);
        Cell at = i == 0 ? lv.engineer : i == 1 ? lv.scout : lv.runner;
        for (const Plans::Command& cmd : sim.planOf(rb)) {
            if (!cmd) continue;
            Vector2 a = tileCenter(lv, at), b = tileCenter(lv, *cmd);
            a = {a.x + offset.x, a.y + offset.y};
            b = {b.x + offset.x, b.y + offset.y};
            DrawLineEx(a, b, sel ? 6.0f : 3.0f, col);
            DrawCircleV(b, sel ? 7.0f : 4.0f, col);
            at = *cmd;
        }
        if (sel) {
            // Highlight the selected robot and its planned endpoint.
            const Vector2 c = tileCenter(lv, sim.position(rb));
            DrawRing(c, t * 0.34f, t * 0.40f, 0, 360, 36, GOLD);
            const Rectangle end = tileRect(lv, sim.plannedEnd(rb));
            DrawRectangleLinesEx({end.x + 3, end.y + 3, end.width - 6, end.height - 6}, 3, robotColors[i]);
        }
    }
}

// One command row per robot: plan chips (or the live queue during a run).
void drawCommandRows(App& app) {
    const Simulation& sim = app.sim;
    float y = 272;
    for (int i = 0; i < robotCount; ++i) {
        const Robot rb = static_cast<Robot>(i);
        const bool sel = app.selected && *app.selected == rb;
        const Rectangle row{panelX - 6, y - 4, screenW - panelX - 4, 76};
        if (sel) DrawRectangleRec(row, Color{255, 245, 200, 255});
        if (CheckCollisionPointRec(GetMousePosition(), row) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            app.selected = rb;
        DrawCircle(panelX + 10, static_cast<int>(y + 10), 9, robotColors[i]);
        DrawText(TextFormat("%s  %s -> %s", robotName(rb), cellName(sim.position(rb)).c_str(),
                            cellName(sim.plannedEnd(rb)).c_str()),
                 panelX + 26, static_cast<int>(y + 1), 18, BLACK);
        if (!app.runStarted)
            DrawText(TextFormat("%d command(s)", static_cast<int>(sim.planOf(rb).size())), panelX + 400,
                     static_cast<int>(y + 3), 16, GRAY);

        // Before a run: the editable list. During a run: the live FIFO queue (front first).
        const std::vector<Plans::Command> list =
            app.runStarted ? std::vector<Plans::Command>(sim.queue(rb).begin(), sim.queue(rb).end())
                           : sim.planOf(rb);
        bool frontBlocked = false;
        if (app.runStarted && app.lastTick)
            frontBlocked = app.lastTick->actions[i].kind == ActionKind::Blocked;
        if (app.runStarted) {
            const std::string next = list.empty() ? "(empty)" : list[0] ? "Move " + cellName(*list[0]) : "Wait";
            DrawText(("Next: " + next).c_str(), panelX + 400, static_cast<int>(y + 3), 16,
                     frontBlocked ? RED : DARKBLUE);
        }
        const int perLine = 11;
        for (int k = 0; k < static_cast<int>(list.size()) && k < 2 * perLine; ++k) {
            const Rectangle chip{panelX + 26.0f + (k % perLine) * 48.0f, y + 24 + (k / perLine) * 26.0f, 44, 23};
            Color fill = list[k] ? Color{230, 236, 245, 255} : Color{240, 240, 240, 255};
            if (app.runStarted && k == 0) fill = frontBlocked ? Color{255, 190, 190, 255} : Color{255, 230, 140, 255};
            DrawRectangleRec(chip, fill);
            DrawRectangleLinesEx(chip, 1, Fade(robotColors[i], 0.8f));
            centeredText(list[k] ? cellName(*list[k]).c_str() : "Wait", {chip.x + 22, chip.y + 12}, 14, BLACK);
        }
        if (list.size() > 2u * perLine)
            DrawText(TextFormat("+%d", static_cast<int>(list.size()) - 2 * perLine), panelX + 560,
                     static_cast<int>(y + 50), 16, GRAY);
        if (list.empty()) DrawText(app.runStarted ? "(queue empty)" : "(no commands - robot stays put)", panelX + 26, static_cast<int>(y + 28), 16, GRAY);
        y += 82;
    }
}

bool canEditPlans(const App& app) { return !app.runStarted; }

// ---------------------------------------------------------------------------
// Playback and blocked-move explanations (Task 9)
// ---------------------------------------------------------------------------

void addEvent(App& app, const std::string& text, bool problem = false) {
    app.events.emplace_back(text, problem);
    while (app.events.size() > maxEvents) app.events.pop_front();
}

std::string effectOf(const Level& lv, const ActionReport& a, const TickReport& rep) {
    if (a.robot == Robot::Engineer && a.target == lv.plate) return " | gate opens";
    if (a.robot == Robot::Engineer && a.from == lv.plate) return " | gate closes";
    if (a.robot == Robot::Scout && a.target == lv.switchTile) return " | cart frozen";
    if (a.robot == Robot::Runner && a.target == lv.core) return " | core collected";
    if (a.robot == Robot::Runner && rep.delivered && a.target == lv.exit) return " | core DELIVERED";
    return "";
}

void beginRun(App& app) {
    app.sim.startRun(); // fresh state, plans copied into three FIFO queues
    app.runStarted = true;
    app.timer = 0.0f;
    app.lastTick.reset();
    app.events.clear();
    std::printf("=== Run started: %s ===\n", app.levelName.c_str());
    for (int i = 0; i < robotCount; ++i) {
        const Robot r = static_cast<Robot>(i);
        std::printf("  %-9s %s\n", robotName(r), planToText(app.sim.planOf(r)).c_str());
    }
    addEvent(app, "Run started - plans copied into the queues");
}

void doTick(App& app) {
    const TickReport rep = app.sim.stepTick();
    app.lastTick = rep;
    std::printf("%s", describeTick(rep).c_str());
    std::printf("%s", queueFrontsText(app.sim).c_str());
    const Level& lv = app.sim.level();
    for (const ActionReport& a : rep.actions) {
        const std::string head = "Tick " + std::to_string(rep.tick) + " | " + robotName(a.robot);
        switch (a.kind) {
            case ActionKind::Moved:
                addEvent(app, head + " " + cellName(a.from) + " -> " + cellName(a.target) + effectOf(lv, a, rep));
                break;
            case ActionKind::Blocked:
                addEvent(app, head + " at " + cellName(a.from) + " | " + cellName(a.target) + " blocked by " +
                                  a.reason + " | Move retained",
                         true);
                break;
            case ActionKind::Waited:
                addEvent(app, head + " waits at " + cellName(a.from));
                break;
            case ActionKind::Idle:
                break;
        }
    }
    if (rep.cart.kind == CartAction::Moved)
        addEvent(app, "Tick " + std::to_string(rep.tick) + " | Cart " + cellName(rep.cart.from) + " -> " +
                          cellName(rep.cart.to));
    if (rep.cart.kind == CartAction::Blocked)
        addEvent(app, "Tick " + std::to_string(rep.tick) + " | Cart stays at " + cellName(rep.cart.from) + " (" +
                          cellName(rep.cart.to) + " occupied)");
    if (rep.result == ReplayResult::Delivered) addEvent(app, "WIN - core delivered on tick " + std::to_string(rep.tick));
    if (rep.result == ReplayResult::Failed) addEvent(app, "FAILED - tick 12 reached without delivery", true);
    if (app.sim.finished()) {
        app.running = false; // stop advancing on victory or timeout
        std::printf("=== Run finished: %s ===\n", outcomeText(app.sim).c_str());
    }
}

// Called before drawing every frame: turns running time into ticks.
void updatePlayback(App& app) {
    if (!app.running) return; // paused: the simulation clock is frozen
    app.timer += GetFrameTime();
    while (app.running && app.timer >= tickSeconds) {
        app.timer -= tickSeconds;
        doTick(app);
    }
}

void drawPlaybackControls(App& app) {
    const bool finished = app.sim.finished();
    const bool keys = !app.seedFocused;
    const float x = panelX + 196, y = 14, w = 84, gap = 8;

    // Run: start or resume. Resume keeps using the current queues.
    if (button({x, y, w, 36}, "Run", !finished && !app.running, app.running) ||
        (keys && IsKeyPressed(KEY_SPACE) && !finished && !app.running)) {
        if (!app.runStarted) beginRun(app);
        app.running = true;
        addEvent(app, "Run");
    } else if (button({x + w + gap, y, w, 36}, "Pause", app.running) ||
               (keys && IsKeyPressed(KEY_SPACE) && app.running)) {
        app.running = false; // freeze the clock; drawing and input continue
        addEvent(app, "Paused at tick " + std::to_string(app.sim.tick()));
    }
    // Step: from planning or pause, exactly one tick, then stay paused.
    if (button({x + 2 * (w + gap), y, w, 36}, "Step", !finished && !app.running) ||
        (keys && IsKeyPressed(KEY_S) && !finished && !app.running)) {
        if (!app.runStarted) beginRun(app);
        doTick(app);
    }
    // Reset: same map, tick 0, initial state, editable plans kept.
    if (button({x + 3 * (w + gap), y, w, 36}, "Reset") || (keys && IsKeyPressed(KEY_R))) {
        app.sim.reset();
        resetPlayback(app);
        setPlanMessage(app, "Reset: plans kept and editable again.", false);
        std::printf("=== Reset ===\n");
    }
    const char* mode = finished ? "Finished - Reset to retry"
                     : app.running ? "Running - 0.5 s per tick"
                     : app.runStarted ? "Paused - Run or Step"
                                      : "Planning - plans editable";
    DrawText(mode, screenW - 20 - MeasureText(mode, 16), 60, 16, GRAY);
}

// Red outline, cross and cause on every destination blocked in the last tick.
void drawBlocked(const App& app) {
    if (!app.lastTick) return;
    const Level& lv = app.sim.level();
    const int t = tileSize(lv);
    const int label = std::max(12, t / 7);
    for (const ActionReport& a : app.lastTick->actions) {
        if (a.kind != ActionKind::Blocked) continue;
        const Rectangle r = tileRect(lv, a.target);
        DrawRectangleRec(r, Fade(RED, 0.18f));
        DrawRectangleLinesEx(r, 5, RED);
        DrawLineEx(tileCenter(lv, a.from), tileCenter(lv, a.target), 4, Fade(RED, 0.8f));
        const std::string cause = a.reason;
        const int w = MeasureText(cause.c_str(), label);
        const Vector2 c = tileCenter(lv, a.target);
        DrawRectangle(static_cast<int>(c.x) - w / 2 - 4, static_cast<int>(r.y + r.height - label - 10), w + 8,
                      label + 6, RED);
        DrawText(cause.c_str(), static_cast<int>(c.x) - w / 2, static_cast<int>(r.y + r.height - label - 7), label,
                 WHITE);
    }
}

void drawEvents(const App& app) {
    const int y0 = 524;
    DrawText("Recent events", panelX, y0, 18, GRAY);
    int y = y0 + 24;
    if (app.events.empty()) DrawText("(none yet - press Run or Step)", panelX, y, 16, GRAY);
    for (const auto& [text, problem] : app.events) {
        DrawText(text.c_str(), panelX, y, 16, problem ? RED : DARKGRAY);
        y += 20;
    }
}

} // namespace

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(screenW, screenH, "Core Relay");
    SetTargetFPS(60);

    App app;

    while (!WindowShouldClose()) {
        handleBoardClick(app);
        updatePlayback(app);

        BeginDrawing();
        ClearBackground(RAYWHITE);
        drawBoard(app);
        drawRoutes(app);
        drawBlocked(app);
        drawRobots(app);
        drawStatus(app);
        drawLevelControls(app);
        drawPlanControls(app);
        drawCommandRows(app);
        drawPlaybackControls(app);
        drawEvents(app);
        EndDrawing();
        std::fflush(stdout);
    }

    CloseWindow();
    return 0;
}
