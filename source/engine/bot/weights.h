#pragma once

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <random>

namespace Gomoku {

struct BotWeights {
    // Player name (loaded from CSV)
    std::string name;

    // Pattern scores for own pieces
    float five = 1000000.0f;      // Winning
    float openFour = 100000.0f;   // _XXXX_ (unstoppable)
    float closedFour = 10000.0f;  // OXXXX_ or _XXXXO
    float openThree = 1000.0f;    // _XXX_
    float closedThree = 100.0f;   // OXXX_ or _XXXO
    float openTwo = 10.0f;        // _XX_
    float closedTwo = 1.0f;       // OXX_ or _XXO
    
    // Multiplier for opponent's patterns (defense priority)
    float defenseFactor = 1.1f;
    
    // Positional bonuses
    float centerBonus = 5.0f;     // Per cell closer to center
    float connectivityBonus = 2.0f; // Adjacent to own stones
    
    // Search parameters
    int maxDepth = 4;
    int beamWidth = 15;           // Top N moves to consider
    
    bool loadFromCsv(const std::string& path) {
        std::ifstream file(path);
        if (!file) {
            std::cout << "[Weights] Failed to open " << path << "\n";
            return false;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            
            std::istringstream iss(line);
            std::string key;

            if (!std::getline(iss, key, ',')) continue;

            // Trim whitespace from key
            while (!key.empty() && std::isspace(key.back())) key.pop_back();
            while (!key.empty() && std::isspace(key.front())) key.erase(0, 1);

            if (key == "name") {
                std::string val;
                if (std::getline(iss, val)) {
                    while (!val.empty() && std::isspace(val.front())) val.erase(0, 1);
                    while (!val.empty() && std::isspace(val.back())) val.pop_back();
                    name = val;
                }
            } else {
                float value;
                if (iss >> value) {
                    if (!setByName(key, value)) {
                        std::cout << "[Weights] Unknown parameter: " << key << "\n";
                    }
                }
            }
        }
        
        std::cout << "[Weights] Loaded from " << path << "\n";
        return true;
    }
    
    bool saveToCsv(const std::string& path) const {
        std::ofstream file(path);
        if (!file) {
            std::cout << "[Weights] Failed to save to " << path << "\n";
            return false;
        }
        
        file << "# Bot weights configuration\n";
        if (!name.empty()) {
            file << "name," << name << "\n";
        }
        file << "five," << five << "\n";
        file << "openFour," << openFour << "\n";
        file << "closedFour," << closedFour << "\n";
        file << "openThree," << openThree << "\n";
        file << "closedThree," << closedThree << "\n";
        file << "openTwo," << openTwo << "\n";
        file << "closedTwo," << closedTwo << "\n";
        file << "defenseFactor," << defenseFactor << "\n";
        file << "centerBonus," << centerBonus << "\n";
        file << "connectivityBonus," << connectivityBonus << "\n";
        file << "maxDepth," << maxDepth << "\n";
        file << "beamWidth," << beamWidth << "\n";
        
        std::cout << "[Weights] Saved to " << path << "\n";
        return true;
    }
    
    void mutate(float factor = 0.2f) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<float> dist(1.0f - factor, 1.0f + factor);
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        
        auto maybeModify = [&](float& val) {
            if (chance(gen) < 0.3f) {
                val *= dist(gen);
            }
        };
        
        maybeModify(five);
        maybeModify(openFour);
        maybeModify(closedFour);
        maybeModify(openThree);
        maybeModify(closedThree);
        maybeModify(openTwo);
        maybeModify(closedTwo);
        maybeModify(defenseFactor);
        maybeModify(centerBonus);
        maybeModify(connectivityBonus);
    }

private:
    bool setByName(const std::string& name, float value) {
        if (name == "five") five = value;
        else if (name == "openFour") openFour = value;
        else if (name == "closedFour") closedFour = value;
        else if (name == "openThree") openThree = value;
        else if (name == "closedThree") closedThree = value;
        else if (name == "openTwo") openTwo = value;
        else if (name == "closedTwo") closedTwo = value;
        else if (name == "defenseFactor") defenseFactor = value;
        else if (name == "centerBonus") centerBonus = value;
        else if (name == "connectivityBonus") connectivityBonus = value;
        else if (name == "maxDepth") maxDepth = static_cast<int>(value);
        else if (name == "beamWidth") beamWidth = static_cast<int>(value);
        else return false;
        return true;
    }
};

} // namespace Gomoku
