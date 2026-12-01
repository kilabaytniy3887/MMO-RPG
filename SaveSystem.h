#pragma once
#include <string>
#include <fstream>
#include <iostream>
#include <cstdint>
#include <iterator>

// --- Memento Pattern ---
struct GameMemento {
    std::string magic = "GAME_SAVE_V1";
    std::string payload;
    uint32_t checksum = 0;
};

// --- File Validator ---
class FileValidator {
public:
    static uint32_t calculateCRC32(const std::string& data) {
        uint32_t crc = 0xFFFFFFFF;
        for (char c : data) {
            crc ^= static_cast<uint8_t>(c);
            for (int i = 0; i < 8; ++i) {
                if (crc & 1) crc = (crc >> 1) ^ 0xEDB88320;
                else crc >>= 1;
            }
        }
        return ~crc;
    }

    static bool validate(const GameMemento& memento) {
        if (memento.magic != "GAME_SAVE_V1") {
            std::cout << "[Validator] Error: Invalid file signature!\n";
            return false;
        }
        uint32_t calculated = calculateCRC32(memento.payload);
        if (calculated != memento.checksum) {
            std::cout << "[Validator] Error: Checksum mismatch! (Expected: "
                << memento.checksum << ", Got: " << calculated << ")\n";
            return false;
        }
        return true;
    }
};

// --- Saver ---
class GameSaver {
public:
    static bool save(const GameMemento& memento, const std::string& filename) {
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cout << "[Saver] Failed to open file for writing: " << filename << "\n";
            return false;
        }

        file << memento.magic << "\n";
        file << memento.checksum << "\n";
        file << memento.payload;

        std::cout << "[Saver] Game successfully saved to " << filename << "\n";
        return true; // RAII will close the file automatically
    }
};

// --- Loader ---
class GameLoader {
public:
    static bool load(GameMemento& memento, const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cout << "[Loader] Failed to open file for reading: " << filename << "\n";
            return false;
        }

        std::string magic;
        uint32_t checksum;

        std::getline(file, magic);
        file >> checksum;
        file.ignore(); // Skip the newline after checksum

        std::string payload((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        memento.magic = magic;
        memento.checksum = checksum;
        memento.payload = payload;

        if (!FileValidator::validate(memento)) {
            std::cout << "[Loader] Load aborted. File is corrupted or incompatible.\n";
            return false;
        }

        std::cout << "[Loader] File successfully validated.\n";
        return true;
    }
};