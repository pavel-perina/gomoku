#include <iostream>
#include <iomanip>
#include <thread>
#include <memory>
#include <fstream>
#include <sstream>
#include <chrono>
#include <ctime>

#include "common/board.h"
#include "common/connection.h"
#include "common/results.h"
#include "server/server.h"
#include "bot/bot.h"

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

GameResult runMatch(PlayerStats& black, PlayerStats& white, const std::string& replayFile, bool verbose) {
    auto [serverToBlack, blackToServer] = LocalConnection::createPair();
    auto [serverToWhite, whiteToServer] = LocalConnection::createPair();

    Server server(std::move(serverToBlack), std::move(serverToWhite));
    server.setReplayFile(replayFile);

    Bot blackBot(std::move(blackToServer), black.name);
    Bot whiteBot(std::move(whiteToServer), white.name);

    if (!blackBot.loadWeights(black.weightsFile)) {
        std::cerr << "Warning: Could not load " << black.weightsFile << ", using defaults\n";
    }
    if (!whiteBot.loadWeights(white.weightsFile)) {
        std::cerr << "Warning: Could not load " << white.weightsFile << ", using defaults\n";
    }

    GameResult result;

    std::streambuf* origCout = nullptr;
    std::ofstream nullStream;
    if (!verbose) {
        nullStream.open("/dev/null");
        origCout = std::cout.rdbuf(nullStream.rdbuf());
    }

    std::thread serverThread([&server, &result]() {
        result = server.run();
    });

    std::thread blackThread([&blackBot]() {
        blackBot.run();
    });

    std::thread whiteThread([&whiteBot]() {
        whiteBot.run();
    });

    blackThread.join();
    whiteThread.join();
    serverThread.join();

    if (!verbose) {
        std::cout.rdbuf(origCout);
    }

    return result;
}

void runTournament(PlayerStats& player1, PlayerStats& player2, int gamesPerSide, bool verbose) {
    std::cout << "=== Gomoku Tournament ===\n";
    std::cout << "Players: " << player1.name << " vs " << player2.name << "\n";
    std::cout << "Games per side: " << gamesPerSide << " (total: " << gamesPerSide * 2 << ")\n";
    std::cout << "Starting ELO: " << player1.elo << "\n\n";

    int matchNum = 0;
    std::string ts = timestamp();

    // Player1 plays black N times
    std::cout << "--- " << player1.name << " as Black ---\n";
    for (int i = 0; i < gamesPerSide; i++) {
        std::ostringstream replayName;
        replayName << ts << "_match_" << std::setfill('0') << std::setw(3) << matchNum
                   << "_" << player1.name << "_vs_" << player2.name << ".txt";

        GameResult result = runMatch(player1, player2, replayName.str(), verbose);

        std::cout << "Match " << matchNum << " (" << player1.name << " B vs " << player2.name << " W): ";

        if (result == GameResult::BlackWins) {
            std::cout << player1.name << " wins\n";
        } else if (result == GameResult::WhiteWins) {
            std::cout << player2.name << " wins\n";
        } else {
            std::cout << "Draw\n";
        }
        recordResult(result, player1, player2);

        matchNum++;
    }

    // Player2 plays black N times
    std::cout << "\n--- " << player2.name << " as Black ---\n";
    for (int i = 0; i < gamesPerSide; i++) {
        std::ostringstream replayName;
        replayName << ts << "_match_" << std::setfill('0') << std::setw(3) << matchNum
                   << "_" << player2.name << "_vs_" << player1.name << ".txt";

        GameResult result = runMatch(player2, player1, replayName.str(), verbose);

        std::cout << "Match " << matchNum << " (" << player2.name << " B vs " << player1.name << " W): ";

        if (result == GameResult::BlackWins) {
            std::cout << player2.name << " wins\n";
        } else if (result == GameResult::WhiteWins) {
            std::cout << player1.name << " wins\n";
        } else {
            std::cout << "Draw\n";
        }
        recordResult(result, player2, player1);

        matchNum++;
    }

    printStandings({player1, player2});
    std::cout << "\nReplays saved to match_*.txt\n";
}

void createDefaultWeightsFile(const std::string& filename, const std::string& name) {
    std::ofstream file(filename);
    if (!file) {
        std::cerr << "Could not create " << filename << "\n";
        return;
    }

    file << "# Bot weights configuration\n";
    file << "name," << name << "\n";
    file << "five,100000\n";
    file << "openFour,50000\n";
    file << "closedFour,5000\n";
    file << "openThree,2000\n";
    file << "closedThree,200\n";
    file << "openTwo,50\n";
    file << "closedTwo,5\n";
    file << "defenseFactor,0.95\n";
    file << "centerBonus,3\n";
    file << "connectivityBonus,1\n";
    file << "maxDepth,4\n";
    file << "beamWidth,12\n";

    std::cout << "Created default weights file: " << filename << "\n";
}

void printUsage(const char* program) {
    std::cout << "Gomoku Battle - Bot vs Bot Tournament\n\n";
    std::cout << "Usage: " << program << " [options]\n\n";
    std::cout << "Options:\n";
    std::cout << "  -1 <file>           First bot weights CSV (default: alice_weights.csv)\n";
    std::cout << "  -2 <file>           Second bot weights CSV (default: bob_weights.csv)\n";
    std::cout << "  -n <num>            Games per side (default: 5, total = 2*n)\n";
    std::cout << "  -v, --verbose       Show detailed game output\n";
    std::cout << "  --create-weights    Generate default CSV weight files\n";
    std::cout << "  -h, --help          Show this help\n";
}

int main(int argc, char* argv[]) {
    std::string weights1 = "alice_weights.csv";
    std::string weights2 = "bob_weights.csv";
    int gamesPerSide = 5;
    bool verbose = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--create-weights") {
            createDefaultWeightsFile("alice_weights.csv", "Alice");
            createDefaultWeightsFile("bob_weights.csv", "Bob");
            createDefaultWeightsFile("default_weights.csv", "Default");
            return 0;
        } else if (arg == "-1" && i + 1 < argc) {
            weights1 = argv[++i];
        } else if (arg == "-2" && i + 1 < argc) {
            weights2 = argv[++i];
        } else if (arg == "-n" && i + 1 < argc) {
            gamesPerSide = std::stoi(argv[++i]);
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        }
    }

    // Load names from weight files
    BotWeights w1, w2;
    w1.loadFromCsv(weights1);
    w2.loadFromCsv(weights2);

    PlayerStats player1;
    player1.name = w1.name.empty() ? "Player1" : w1.name;
    player1.weightsFile = weights1;

    PlayerStats player2;
    player2.name = w2.name.empty() ? "Player2" : w2.name;
    player2.weightsFile = weights2;

    // Check if weight files exist
    std::ifstream f1(weights1), f2(weights2);
    if (!f1 || !f2) {
        std::cout << "Weight files not found. Creating defaults...\n\n";
        if (!f1) createDefaultWeightsFile(weights1, "Player1");
        if (!f2) createDefaultWeightsFile(weights2, "Player2");
        // Reload names
        w1.loadFromCsv(weights1);
        w2.loadFromCsv(weights2);
        player1.name = w1.name.empty() ? "Player1" : w1.name;
        player2.name = w2.name.empty() ? "Player2" : w2.name;
        std::cout << "\n";
    }

    runTournament(player1, player2, gamesPerSide, verbose);
    return 0;
}
