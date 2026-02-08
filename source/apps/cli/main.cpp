#include <iostream>
#include <thread>
#include <memory>
#include <fstream>
#include <sstream>
#include <chrono>
#include <ctime>

#include "common/board.h"
#include "common/connection.h"
#include "server/server.h"
#include "bot/bot.h"
#include "ncurses_player.h"

using namespace Gomoku;

std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    localtime_r(&t, &tm);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y%m%d_%H%M");
    return oss.str();
}

void runPlay(const std::string& botWeightsFile, bool humanPlaysWhite) {
    // Load bot weights to get bot name
    BotWeights botWeights;
    if (!botWeights.loadFromCsv(botWeightsFile)) {
        std::cerr << "Could not load bot weights from " << botWeightsFile << "\n";
        return;
    }
    std::string botName = botWeights.name.empty() ? "Bot" : botWeights.name;

    // Create connections
    // Human is one color, bot is the other
    auto [serverToHuman, humanToServer] = LocalConnection::createPair();
    auto [serverToBot, botToServer] = LocalConnection::createPair();

    std::unique_ptr<Connection> serverBlack, serverWhite;
    std::unique_ptr<Connection> humanConn, botConn;

    if (humanPlaysWhite) {
        serverBlack = std::move(serverToBot);
        serverWhite = std::move(serverToHuman);
        botConn = std::move(botToServer);
        humanConn = std::move(humanToServer);
    } else {
        serverBlack = std::move(serverToHuman);
        serverWhite = std::move(serverToBot);
        humanConn = std::move(humanToServer);
        botConn = std::move(botToServer);
    }

    Server server(std::move(serverBlack), std::move(serverWhite));

    std::string replayFile = timestamp() + "_Player_vs_" + botName + ".txt";
    server.setReplayFile(replayFile);

    Bot bot(std::move(botConn), botName);
    bot.setWeights(botWeights);

    NcursesPlayer human(std::move(humanConn));

    // Redirect cout to /dev/null — server/bot output would corrupt ncurses
    std::streambuf* origCout = std::cout.rdbuf();
    std::ofstream nullStream("/dev/null");
    std::cout.rdbuf(nullStream.rdbuf());

    GameResult result;
    std::thread serverThread([&server, &result]() {
        result = server.run();
    });

    std::thread botThread([&bot]() {
        bot.run();
    });

    // NcursesPlayer uses ncurses (not cout), so redirection doesn't affect it
    human.run();

    botThread.join();
    serverThread.join();

    std::cout.rdbuf(origCout);
    std::cout << "Replay saved to " << replayFile << "\n";
}

void printUsage(const char* program) {
    std::cout << "Gomoku CLI - Human vs Bot (ncurses)\n\n";
    std::cout << "Usage: " << program << " [options]\n\n";
    std::cout << "Options:\n";
    std::cout << "  -b <file>           Bot weights CSV (default: default_weights.csv)\n";
    std::cout << "  --white             Play as white (default: black)\n";
    std::cout << "  -h, --help          Show this help\n";
}

int main(int argc, char* argv[]) {
    std::string botWeights = "default_weights.csv";
    bool humanPlaysWhite = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-b" && i + 1 < argc) {
            botWeights = argv[++i];
        } else if (arg == "--white") {
            humanPlaysWhite = true;
        } else if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        }
    }

    runPlay(botWeights, humanPlaysWhite);
    return 0;
}
