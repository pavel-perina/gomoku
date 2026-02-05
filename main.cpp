#include <iostream>
#include <iomanip>
#include <thread>
#include <memory>
#include <cmath>
#include <fstream>
#include <sstream>

#include "common/board.h"
#include "common/connection.h"
#include "server/server.h"
#include "bot/bot.h"

using namespace Gomoku;

struct PlayerStats {
    std::string name;
    std::string weightsFile;
    int wins = 0;
    int losses = 0;
    int draws = 0;
    double elo = 1500.0;
    
    int gamesPlayed() const { return wins + losses + draws; }
    
    double winRate() const {
        int total = gamesPlayed();
        return total > 0 ? (double)wins / total : 0.0;
    }
};

// ELO calculation
// K-factor determines how much ratings change per game
constexpr double ELO_K = 32.0;

double expectedScore(double ratingA, double ratingB) {
    return 1.0 / (1.0 + std::pow(10.0, (ratingB - ratingA) / 400.0));
}

void updateElo(PlayerStats& winner, PlayerStats& loser, bool isDraw = false) {
    double expectedWinner = expectedScore(winner.elo, loser.elo);
    double expectedLoser = expectedScore(loser.elo, winner.elo);
    
    if (isDraw) {
        winner.elo += ELO_K * (0.5 - expectedWinner);
        loser.elo += ELO_K * (0.5 - expectedLoser);
    } else {
        winner.elo += ELO_K * (1.0 - expectedWinner);
        loser.elo += ELO_K * (0.0 - expectedLoser);
    }
}

GameResult runMatch(PlayerStats& black, PlayerStats& white, const std::string& replayFile, bool verbose) {
    auto [serverToBlack, blackToServer] = LocalConnection::createPair();
    auto [serverToWhite, whiteToServer] = LocalConnection::createPair();
    
    Server server(std::move(serverToBlack), std::move(serverToWhite));
    server.setReplayFile(replayFile);
    
    Bot blackBot(std::move(blackToServer), black.name);
    Bot whiteBot(std::move(whiteToServer), white.name);
    
    // Load weights from files
    if (!blackBot.loadWeights(black.weightsFile)) {
        std::cerr << "Warning: Could not load " << black.weightsFile << ", using defaults\n";
    }
    if (!whiteBot.loadWeights(white.weightsFile)) {
        std::cerr << "Warning: Could not load " << white.weightsFile << ", using defaults\n";
    }
    
    GameResult result;
    
    // Suppress output during tournament unless verbose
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
    
    // Restore cout
    if (!verbose) {
        std::cout.rdbuf(origCout);
    }
    
    return result;
}

void runTournament(PlayerStats& alice, PlayerStats& bob, int gamesPerSide, bool verbose) {
    std::cout << "=== Gomoku Tournament ===\n";
    std::cout << "Players: " << alice.name << " vs " << bob.name << "\n";
    std::cout << "Games per side: " << gamesPerSide << " (total: " << gamesPerSide * 2 << ")\n";
    std::cout << "Starting ELO: " << alice.elo << "\n\n";
    
    int matchNum = 0;
    
    // Alice plays black N times
    std::cout << "--- " << alice.name << " as Black ---\n";
    for (int i = 0; i < gamesPerSide; i++) {
        std::ostringstream replayName;
        replayName << "match_" << std::setfill('0') << std::setw(3) << matchNum 
                   << "_" << alice.name << "_vs_" << bob.name << ".txt";
        
        GameResult result = runMatch(alice, bob, replayName.str(), verbose);
        
        std::cout << "Match " << matchNum << " (" << alice.name << " B vs " << bob.name << " W): ";
        
        if (result == GameResult::BlackWins) {
            std::cout << alice.name << " wins\n";
            alice.wins++;
            bob.losses++;
            updateElo(alice, bob);
        } else if (result == GameResult::WhiteWins) {
            std::cout << bob.name << " wins\n";
            bob.wins++;
            alice.losses++;
            updateElo(bob, alice);
        } else {
            std::cout << "Draw\n";
            alice.draws++;
            bob.draws++;
            updateElo(alice, bob, true);
        }
        
        matchNum++;
    }
    
    // Bob plays black N times
    std::cout << "\n--- " << bob.name << " as Black ---\n";
    for (int i = 0; i < gamesPerSide; i++) {
        std::ostringstream replayName;
        replayName << "match_" << std::setfill('0') << std::setw(3) << matchNum 
                   << "_" << bob.name << "_vs_" << alice.name << ".txt";
        
        GameResult result = runMatch(bob, alice, replayName.str(), verbose);
        
        std::cout << "Match " << matchNum << " (" << bob.name << " B vs " << alice.name << " W): ";
        
        if (result == GameResult::BlackWins) {
            std::cout << bob.name << " wins\n";
            bob.wins++;
            alice.losses++;
            updateElo(bob, alice);
        } else if (result == GameResult::WhiteWins) {
            std::cout << alice.name << " wins\n";
            alice.wins++;
            bob.losses++;
            updateElo(alice, bob);
        } else {
            std::cout << "Draw\n";
            alice.draws++;
            bob.draws++;
            updateElo(bob, alice, true);
        }
        
        matchNum++;
    }
    
    // Print results
    std::cout << "\n=== Tournament Results ===\n";
    std::cout << std::left << std::setw(10) << "Player" 
              << std::right << std::setw(6) << "Wins"
              << std::setw(8) << "Losses"
              << std::setw(7) << "Draws"
              << std::setw(10) << "WinRate"
              << std::setw(10) << "ELO" << "\n";
    std::cout << std::string(51, '-') << "\n";
    
    auto printPlayer = [](const PlayerStats& p) {
        std::cout << std::left << std::setw(10) << p.name
                  << std::right << std::setw(6) << p.wins
                  << std::setw(8) << p.losses
                  << std::setw(7) << p.draws
                  << std::setw(9) << std::fixed << std::setprecision(1) << (p.winRate() * 100) << "%"
                  << std::setw(10) << std::fixed << std::setprecision(1) << p.elo << "\n";
    };
    
    printPlayer(alice);
    printPlayer(bob);
    
    std::cout << "\nReplays saved to match_*.txt\n";
}

void createDefaultWeightsFile(const std::string& filename) {
    std::ofstream file(filename);
    if (!file) {
        std::cerr << "Could not create " << filename << "\n";
        return;
    }
    
    file << "# Bot weights configuration\n";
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

int main(int argc, char* argv[]) {
    std::cout << "Gomoku Tournament System\n\n";
    
    int gamesPerSide = 5;  // Default: 5 games each side = 10 total
    bool verbose = false;
    
    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-n" && i + 1 < argc) {
            gamesPerSide = std::stoi(argv[++i]);
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (arg == "--create-weights") {
            createDefaultWeightsFile("alice_weights.csv");
            createDefaultWeightsFile("bob_weights.csv");
            return 0;
        } else if (arg == "-h" || arg == "--help") {
            std::cout << "Usage: " << argv[0] << " [options]\n";
            std::cout << "  -n <num>       Games per side (default: 5, total = 2*n)\n";
            std::cout << "  -v, --verbose  Show detailed game output\n";
            std::cout << "  --create-weights  Create default alice_weights.csv and bob_weights.csv\n";
            std::cout << "  -h, --help     Show this help\n";
            return 0;
        }
    }
    
    // Check if weight files exist
    std::ifstream aliceFile("alice_weights.csv");
    std::ifstream bobFile("bob_weights.csv");
    
    if (!aliceFile || !bobFile) {
        std::cout << "Weight files not found. Creating defaults...\n\n";
        if (!aliceFile) createDefaultWeightsFile("alice_weights.csv");
        if (!bobFile) createDefaultWeightsFile("bob_weights.csv");
        std::cout << "\n";
    }
    
    // Setup players
    PlayerStats alice;
    alice.name = "Alice";
    alice.weightsFile = "alice_weights.csv";
    
    PlayerStats bob;
    bob.name = "Bob";
    bob.weightsFile = "bob_weights.csv";
    
    // Run tournament
    runTournament(alice, bob, gamesPerSide, verbose);
    
    return 0;
}
