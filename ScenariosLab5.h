#pragma once
#include "GameFacade.h"
#include "SaveSystem.h"
#include <iostream>
#include <fstream>

// Сценарий 1: Сохранение текущего состояния
inline void scenario51() {
    std::cout << "\n Scenario 1: Saving current state \n";
    AllUnitsFactory factory;
    Base base(4, 4, 5000, 20, 10, 1500, 800, 1200, &factory);
    GameField field(20, 20, 50);
    GameFacade facade(&base, &field, &factory);

    facade.executeUserInput("create unit infantry at 5,5");
    facade.executeUserInput("move unit 1 to 10,10");
    facade.executeUserInput("save game1.sav");
}

// Сценарий 2: Загрузка сохраненного состояния
inline void scenario52() {
    std::cout << "\n Scenario 2: Loading saved state \n";
    AllUnitsFactory factory;
    Base base(4, 4, 5000, 20, 10, 1500, 800, 1200, &factory);
    GameField field(20, 20, 50);
    GameFacade facade(&base, &field, &factory);

    facade.executeUserInput("load game1.sav");
    facade.executeUserInput("stats units");
}

// Сценарий 3: Загрузка поврежденного файла
inline void scenario53() {
    std::cout << "\n Scenario 3: Loading corrupted file \n";
    AllUnitsFactory factory;
    Base base(4, 4, 5000, 20, 10, 1500, 800, 1200, &factory);
    GameField field(20, 20, 50);
    GameFacade facade(&base, &field, &factory);

    std::fstream file("game1.sav", std::ios::in | std::ios::out | std::ios::binary);
    if (file.is_open()) {
        file.seekp(15);
        file.put('X');
        file.close();
        std::cout << "[Test] Modified bytes in game1.sav to corrupt it.\n";
    }
    else {
        std::ofstream badFile("game1.sav");
        badFile << "GAME_SAVE_V1\n12345\nCorruptedPayloadData";
        badFile.close();
        std::cout << "[Test] game1.sav not found. Created a dummy corrupted file.\n";
    }

    facade.executeUserInput("load game1.sav");
}

// Сценарий 4: Сохранение во время активной игры и продолжение
inline void scenario54() {
    std::cout << "\n Scenario 4: Saving during active game \n";
    AllUnitsFactory factory;
    Base base(4, 4, 5000, 20, 10, 1500, 800, 1200, &factory);
    GameField field(20, 20, 50);
    GameFacade facade(&base, &field, &factory);

    facade.executeUserInput("create unit Berserk at 4,5");
    facade.executeUserInput("create unit Mage at 5,5");

    facade.executeUserInput("save mid.sav");

    std::cout << "\n--- Executing attack ---\n";
    facade.executeUserInput("attack unit 1 target 2");

    std::cout << "\n--- Loading mid.sav (restores health before attack) ---\n";
    facade.executeUserInput("load mid.sav");
    facade.executeUserInput("stats");
}