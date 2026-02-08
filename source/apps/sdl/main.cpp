#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <memory>
#include <thread>
#include <fstream>
#include <sstream>
#include <chrono>
#include <ctime>

#include "common/board.h"
#include "common/connection.h"
#include "server/server.h"
#include "bot/bot.h"

#include "sdl_player.h"
#include "board_renderer.h"

using namespace Gomoku;

// ── App state ────────────────────────────────────────────────
struct AppState {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;

    // Game components (alive during a game)
    // Server and Bot must outlive their threads (they own the connections)
    std::shared_ptr<Server> server;
    std::shared_ptr<Bot> bot;
    std::unique_ptr<SdlPlayer> player;
    std::unique_ptr<std::thread> serverThread;
    std::unique_ptr<std::thread> botThread;
    std::unique_ptr<std::thread> playerStartThread;

    // Rendering
    BoardRenderer boardRenderer;
    Position cursor = {BOARD_SIZE / 2, BOARD_SIZE / 2};
    bool cursorVisible = true;    // show keyboard cursor

    // Settings
    std::string botWeightsFile = "default_weights.csv";
    bool humanPlaysWhite = false;

    // Cached game state (updated each frame)
    SdlGameState gameState;
};

// ── Game lifecycle ───────────────────────────────────────────
static std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    localtime_r(&t, &tm);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y%m%d_%H%M");
    return oss.str();
}

static void stopGame(AppState* state) {
    // 1. Stop the player (closes its connection, unblocks recv thread)
    if (state->player) {
        state->player->stop();
    }

    // 2. Join all threads before destroying anything
    if (state->playerStartThread && state->playerStartThread->joinable()) {
        state->playerStartThread->join();
    }
    if (state->botThread && state->botThread->joinable()) {
        state->botThread->join();
    }
    if (state->serverThread && state->serverThread->joinable()) {
        state->serverThread->join();
    }

    // 3. Now safe to destroy — threads are done, no dangling pointers
    state->playerStartThread.reset();
    state->serverThread.reset();
    state->botThread.reset();
    state->player.reset();
    state->server.reset();
    state->bot.reset();
}

static void startGame(AppState* state) {
    stopGame(state);

    auto [serverToHuman, humanToServer] = LocalConnection::createPair();
    auto [serverToBot, botToServer] = LocalConnection::createPair();

    std::unique_ptr<Connection> serverBlack, serverWhite;
    std::unique_ptr<Connection> botConn;

    if (state->humanPlaysWhite) {
        serverBlack = std::move(serverToBot);
        serverWhite = std::move(serverToHuman);
        botConn = std::move(botToServer);
        state->player = std::make_unique<SdlPlayer>(std::move(humanToServer));
    } else {
        serverBlack = std::move(serverToHuman);
        serverWhite = std::move(serverToBot);
        botConn = std::move(botToServer);
        state->player = std::make_unique<SdlPlayer>(std::move(humanToServer));
    }

    // Load bot
    BotWeights botWeights;
    botWeights.loadFromCsv(state->botWeightsFile);
    std::string botName = botWeights.name.empty() ? "Bot" : botWeights.name;

    // Create server and bot — stored in AppState to outlive threads
    state->server = std::make_shared<Server>(std::move(serverBlack), std::move(serverWhite));
    std::string replayFile = timestamp() + "_Player_vs_" + botName + ".txt";
    state->server->setReplayFile(replayFile);

    state->bot = std::make_shared<Bot>(std::move(botConn), botName);
    state->bot->setWeights(botWeights);

    // Suppress cout from server/bot
    state->serverThread = std::make_unique<std::thread>([s = state->server]() {
        std::streambuf* orig = std::cout.rdbuf();
        std::ofstream null("/dev/null");
        std::cout.rdbuf(null.rdbuf());
        s->run();
        std::cout.rdbuf(orig);
    });

    state->botThread = std::make_unique<std::thread>([b = state->bot]() {
        std::streambuf* orig = std::cout.rdbuf();
        std::ofstream null("/dev/null");
        std::cout.rdbuf(null.rdbuf());
        b->run();
        std::cout.rdbuf(orig);
    });

    // Player start blocks on recv (WELCOME), so run in thread
    state->playerStartThread = std::make_unique<std::thread>([state]() {
        state->player->start();
    });

    state->cursor = {BOARD_SIZE / 2, BOARD_SIZE / 2};
}

// ── ImGui side panel ─────────────────────────────────────────
static void renderPanel(AppState* state) {
    const auto& gs = state->gameState;

    ImGui::SetNextWindowPos(ImVec2((float)BoardStyle::TOTAL_SIZE + 10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(220, 300), ImGuiCond_FirstUseEver);

    ImGui::Begin("Gomoku", nullptr, ImGuiWindowFlags_NoCollapse);

    // Status
    ImGui::TextWrapped("%s", gs.status.c_str());
    ImGui::Separator();

    // Game info
    if (gs.gameActive) {
        const char* colorStr = (gs.myColor == Cell::Black) ? "Black (X)" : "White (O)";
        ImGui::Text("You: %s", colorStr);
        ImGui::Text("Moves: %d", gs.board.moveCount());
        ImGui::Separator();
    }

    // New Game button
    if (ImGui::Button("New Game", ImVec2(-1, 30))) {
        startGame(state);
    }

    // Play as white checkbox
    if (!gs.gameActive || gs.gameOver) {
        ImGui::Checkbox("Play as White", &state->humanPlaysWhite);
    }

    ImGui::Separator();

    // Controls help
    ImGui::TextDisabled("Controls:");
    ImGui::TextDisabled("Arrows / Mouse");
    ImGui::TextDisabled("Enter / Click = place");
    ImGui::TextDisabled("Esc = quit app");

    ImGui::End();
}

// ── SDL callbacks ────────────────────────────────────────────

SDL_AppResult SDL_AppInit(void** appstate, int /*argc*/, char* /*argv*/[]) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    auto* state = new AppState();

    int windowW = BoardStyle::TOTAL_SIZE + 240;
    int windowH = BoardStyle::TOTAL_SIZE + 10;

    state->window = SDL_CreateWindow("Gomoku", windowW, windowH, SDL_WINDOW_RESIZABLE);
    if (!state->window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        delete state;
        return SDL_APP_FAILURE;
    }

    state->renderer = SDL_CreateRenderer(state->window, nullptr);
    if (!state->renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(state->window);
        delete state;
        return SDL_APP_FAILURE;
    }

    SDL_SetRenderDrawBlendMode(state->renderer, SDL_BLENDMODE_BLEND);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // Tweak ImGui style to match the retro dark feel
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.FrameRounding = 2.0f;
    style.GrabRounding = 2.0f;

    ImGui_ImplSDL3_InitForSDLRenderer(state->window, state->renderer);
    ImGui_ImplSDLRenderer3_Init(state->renderer);

    state->boardRenderer.setOrigin(5, 5);

    *appstate = state;
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event) {
    auto* state = static_cast<AppState*>(appstate);
    ImGui_ImplSDL3_ProcessEvent(event);

    // Let ImGui capture keyboard/mouse when it wants them
    ImGuiIO& io = ImGui::GetIO();

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS;
    }

    if (event->type == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_ESCAPE) {
        return SDL_APP_SUCCESS;
    }

    // Keyboard input (only if ImGui doesn't want it)
    if (event->type == SDL_EVENT_KEY_DOWN && !io.WantCaptureKeyboard) {
        state->cursorVisible = true;
        switch (event->key.key) {
            case SDLK_UP:
                if (state->cursor.y > 0) state->cursor.y--;
                break;
            case SDLK_DOWN:
                if (state->cursor.y < BOARD_SIZE - 1) state->cursor.y++;
                break;
            case SDLK_LEFT:
                if (state->cursor.x > 0) state->cursor.x--;
                break;
            case SDLK_RIGHT:
                if (state->cursor.x < BOARD_SIZE - 1) state->cursor.x++;
                break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                if (state->player) {
                    state->player->tryMove(state->cursor);
                }
                break;
            default:
                break;
        }
    }

    // Mouse click on board (only if ImGui doesn't want it)
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_LEFT && !io.WantCaptureMouse)
    {
        Position pos = state->boardRenderer.screenToBoard(
            (int)event->button.x, (int)event->button.y);
        if (pos.isValid()) {
            state->cursor = pos;
            state->cursorVisible = true;
            if (state->player) {
                state->player->tryMove(pos);
            }
        }
    }

    // Mouse motion — update cursor to hovered cell
    if (event->type == SDL_EVENT_MOUSE_MOTION && !io.WantCaptureMouse) {
        Position pos = state->boardRenderer.screenToBoard(
            (int)event->motion.x, (int)event->motion.y);
        if (pos.isValid()) {
            state->cursor = pos;
        }
    }

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void* appstate) {
    auto* state = static_cast<AppState*>(appstate);

    // Update cached game state
    if (state->player) {
        state->gameState = state->player->getState();
    }

    // ── ImGui ────────────────────────────────────────────────
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    renderPanel(state);
    ImGui::Render();

    // ── Board rendering ──────────────────────────────────────
    SDL_SetRenderDrawColor(state->renderer,
        BoardStyle::BG.r, BoardStyle::BG.g, BoardStyle::BG.b, 255);
    SDL_RenderClear(state->renderer);

    const auto& gs = state->gameState;
    state->boardRenderer.render(
        state->renderer,
        gs.board,
        state->cursorVisible ? state->cursor : Position{-1, -1},
        gs.lastBlackMove,
        gs.lastWhiteMove,
        gs.winLine
    );

    // ── ImGui overlay ────────────────────────────────────────
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), state->renderer);
    SDL_RenderPresent(state->renderer);

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void* appstate, SDL_AppResult /*result*/) {
    auto* state = static_cast<AppState*>(appstate);

    if (state) {
        stopGame(state);

        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();

        if (state->renderer) SDL_DestroyRenderer(state->renderer);
        if (state->window) SDL_DestroyWindow(state->window);
        delete state;
    }

    SDL_Quit();
}
