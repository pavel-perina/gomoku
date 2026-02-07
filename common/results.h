#pragma once

#include <string>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <vector>
#include "board.h"

namespace Gomoku {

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

constexpr double ELO_K = 32.0;

inline double expectedScore(double ratingA, double ratingB) {
    return 1.0 / (1.0 + std::pow(10.0, (ratingB - ratingA) / 400.0));
}

inline void updateElo(PlayerStats& winner, PlayerStats& loser, bool isDraw = false) {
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

inline void recordResult(GameResult result, PlayerStats& black, PlayerStats& white) {
    if (result == GameResult::BlackWins) {
        black.wins++;
        white.losses++;
        updateElo(black, white);
    } else if (result == GameResult::WhiteWins) {
        white.wins++;
        black.losses++;
        updateElo(white, black);
    } else {
        black.draws++;
        white.draws++;
        updateElo(black, white, true);
    }
}

inline void printStandings(const std::vector<PlayerStats>& players) {
    std::cout << "\n=== Tournament Results ===\n";
    std::cout << std::left << std::setw(10) << "Player"
              << std::right << std::setw(6) << "Wins"
              << std::setw(8) << "Losses"
              << std::setw(7) << "Draws"
              << std::setw(10) << "WinRate"
              << std::setw(10) << "ELO" << "\n";
    std::cout << std::string(51, '-') << "\n";

    for (const auto& p : players) {
        std::cout << std::left << std::setw(10) << p.name
                  << std::right << std::setw(6) << p.wins
                  << std::setw(8) << p.losses
                  << std::setw(7) << p.draws
                  << std::setw(9) << std::fixed << std::setprecision(1) << (p.winRate() * 100) << "%"
                  << std::setw(10) << std::fixed << std::setprecision(1) << p.elo << "\n";
    }
}

} // namespace Gomoku
