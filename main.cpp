#include <iostream>
#include <iomanip>
#include <thread>
#include <memory>

#include "common/board.h"
#include "common/connection.h"
#include "server/server.h"
#include "bot/bot.h"

using namespace Gomoku;

void runBotVsBot() {
    std::cout << "=== Gomoku: Bot vs Bot ===\n\n";
    
    // Create local connection pairs
    auto [serverToBlack, blackToServer] = LocalConnection::createPair();
    auto [serverToWhite, whiteToServer] = LocalConnection::createPair();
    
    // Create server
    Server server(std::move(serverToBlack), std::move(serverToWhite));
    server.setReplayFile("game_replay.txt");
    
    // Create bots with different weights
    Bot blackBot(std::move(blackToServer), "BlackBot");
    Bot whiteBot(std::move(whiteToServer), "WhiteBot");
    
    // Optionally load different weights
    // blackBot.loadWeights("black_weights.csv");
    // whiteBot.loadWeights("white_weights.csv");
    
    // Slightly modify white's weights to make games interesting
    BotWeights whiteWeights;
    whiteWeights.defenseFactor = 1.2f;  // More defensive
    whiteWeights.maxDepth = 3;          // Slightly weaker
    whiteBot.setWeights(whiteWeights);
    
    // Run everything in separate threads
    std::thread serverThread([&server]() {
        GameResult result = server.run();
        std::cout << "\n[Main] Game result: " 
            << (result == GameResult::BlackWins ? "BLACK WINS" :
                result == GameResult::WhiteWins ? "WHITE WINS" :
                result == GameResult::Draw ? "DRAW" : "UNKNOWN") << "\n";
    });
    
    std::thread blackThread([&blackBot]() {
        blackBot.run();
    });
    
    std::thread whiteThread([&whiteBot]() {
        whiteBot.run();
    });
    
    // Wait for completion
    blackThread.join();
    whiteThread.join();
    serverThread.join();
    
    std::cout << "\n=== Game Complete ===\n";
}

void printBoard(const Board& board) {
    std::cout << "\n   ";
    for (int x = 0; x < BOARD_SIZE; x++) {
        std::cout << std::setw(2) << x << " ";
    }
    std::cout << "\n";
    
    for (int y = 0; y < BOARD_SIZE; y++) {
        std::cout << std::setw(2) << y << " ";
        for (int x = 0; x < BOARD_SIZE; x++) {
            Cell c = board.at(x, y);
            char ch = (c == Cell::Black) ? 'X' : (c == Cell::White) ? 'O' : '.';
            std::cout << " " << ch << " ";
        }
        std::cout << "\n";
    }
}

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    std::cout << "Gomoku Game Engine\n\n";
    
    runBotVsBot();
    
    return 0;
}
