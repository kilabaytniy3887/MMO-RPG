#pragma once
#include "Base.h"
#include "GameField.h"
#include "UnitFactory.h"
#include "GameEntities.h"
#include "Logger.h"
#include "SaveSystem.h"
#include <vector>
#include <memory>
#include <iostream>
#include <algorithm>
#include <map>
#include <sstream>
#include <iomanip>

class ICommand;

class GameMediator {
private:
    Base* base;
    GameField* field;
    AllUnitsFactory* factory;
    LoggingProxy* logger;

    std::vector<Building> buildings;
    std::vector<Research> research;
    std::vector<std::unique_ptr<ICommand>> history;

    int nextBuildingId;
    int nextUnitId;
    int currentTurn;

    int currentEnergy;
    int maxEnergy;
    int labLevel;

    bool armorResearchDone;
    bool damageResearchDone;
    bool speedResearchDone;

    int findUnitIndex(int id) {
        for (std::size_t i = 0; i < field->size(); ++i) {
            if (field->getUnit(i)->getId() == id) return static_cast<int>(i);
        }
        return -1;
    }

    bool isBuildingNear(Building::Type type, int x, int y) {
        for (auto& b : buildings) {
            if (b.type == type && b.isBuilt) {
                if (std::abs(b.x - x) <= 1 && std::abs(b.y - y) <= 1) return true;
            }
        }
        return false;
    }

    bool hasBuilding(Building::Type type) {
        for (auto& b : buildings) {
            if (b.type == type && b.isBuilt) return true;
        }
        return false;
    }

    bool isResearchActive(const std::string& name) const {
        for (const auto& r : research) {
            if (r.name == name && r.turnsLeft > 0) return true;
        }
        return false;
    }

    bool isCellFree(int x, int y) const {
        if (x == base->getX() && y == base->getY()) return false;
        for (const auto& b : buildings) {
            if (b.x == x && b.y == y) return false;
        }
        for (std::size_t i = 0; i < field->size(); ++i) {
            Unit* u = field->getUnit(i);
            if (u->getX() == x && u->getY() == y) return false;
        }
        return true;
    }

public:
    GameMediator(Base* b, GameField* f, AllUnitsFactory* fac, LoggingProxy* log = nullptr)
        : base(b), field(f), factory(fac), logger(log), nextBuildingId(1), nextUnitId(1),
        currentTurn(1), currentEnergy(200), maxEnergy(200), labLevel(0),
        armorResearchDone(false), damageResearchDone(false), speedResearchDone(false) {
        if (base) base->setLogger(logger);
        if (field) field->setLogger(logger);
    }

    LoggingProxy* getLogger() const { return logger; }

    void executeCommand(std::unique_ptr<ICommand> cmd);
    void undoLastCommand();

    int getCurrentTurn() const { return currentTurn; }

    int getUnitMovesLeft(int id) {
        int idx = findUnitIndex(id);
        return idx != -1 ? field->getUnit(idx)->getMovesLeft() : 0;
    }

    int getUnitMaxMoves(int id) {
        int idx = findUnitIndex(id);
        return idx != -1 ? field->getUnit(idx)->getSpeed() : 0;
    }

    std::pair<int, int> getBuildingCoords(int id) {
        for (auto& b : buildings) {
            if (b.id == id) return { b.x, b.y };
        }
        return { -1, -1 };
    }

    std::map<std::pair<int, int>, char> getBuildingsForMap() const {
        std::map<std::pair<int, int>, char> res;
        for (const auto& b : buildings) {
            char c = '?';
            if (b.type == Building::Type::Barracks) c = 'b';
            else if (b.type == Building::Type::Hospital) c = 'h';
            else if (b.type == Building::Type::PowerPlant) c = 'e';
            else if (b.type == Building::Type::Laboratory) c = 'u';
            else if (b.type == Building::Type::Warehouse) c = 'w';
            res[{b.x, b.y}] = c;
        }
        return res;
    }

    void update() {
        currentTurn++;
        for (auto& b : buildings) {
            bool wasBuilt = b.isBuilt;
            b.update();
            if (!wasBuilt && b.isBuilt) {
                if (b.type == Building::Type::Laboratory && labLevel < 5) {
                    labLevel++;
                    std::cout << "[Mediator] Lab finished! Lab Level is now " << labLevel << ".\n";
                }
                else if (b.type == Building::Type::PowerPlant) {
                    maxEnergy += 500;
                    std::cout << "[Mediator] Power Plant finished! Max Energy increased to " << maxEnergy << ".\n";
                }
                else if (b.type == Building::Type::Warehouse) {
                    base->increaseStorageLimit(1000);
                    std::cout << "[Mediator] Warehouse finished! Resource storage limit increased to " << base->getMaxResources() << ".\n";
                }
            }
        }

        for (auto it = research.begin(); it != research.end();) {
            it->update();
            if (it->turnsLeft == 0) {
                if (it->name == "ArmorUp" && !armorResearchDone) {
                    armorResearchDone = true;
                    for (std::size_t i = 0; i < field->size(); ++i) field->getUnit(i)->buffArmor(20);
                }
                else if (it->name == "DamageUp" && !damageResearchDone) {
                    damageResearchDone = true;
                    for (std::size_t i = 0; i < field->size(); ++i) field->getUnit(i)->buffDamage(30);
                }
                else if (it->name == "SpeedUp" && !speedResearchDone) {
                    speedResearchDone = true;
                    for (std::size_t i = 0; i < field->size(); ++i) field->getUnit(i)->buffSpeed(1);
                }
                it = research.erase(it);
            }
            else {
                ++it;
            }
        }

        for (std::size_t i = 0; i < field->size(); ++i) {
            field->getUnit(i)->resetMoves();
            field->getUnit(i)->setOrder("Idle");
        }

        int energyBalance = 0;
        for (auto& b : buildings) {
            if (b.isBuilt) {
                if (b.type == Building::Type::PowerPlant) energyBalance += 100;
                else if (b.type == Building::Type::Barracks) energyBalance -= 20;
                else if (b.type == Building::Type::Hospital) energyBalance -= 20;
                else if (b.type == Building::Type::Laboratory) energyBalance -= 30;
                else if (b.type == Building::Type::Warehouse) energyBalance -= 5;
            }
        }

        currentEnergy += energyBalance;
        if (currentEnergy > maxEnergy) currentEnergy = maxEnergy;
        else if (currentEnergy < 0) {
            currentEnergy = 0;
            std::cout << "[Mediator] WARNING: Energy depleted!\n";
        }
    }

    int buildBuilding(const std::string& type, int x, int y) {
        if (x < 0 || x >= field->getWidth() || y < 0 || y >= field->getHeight()) {
            std::cout << "[Mediator] Coordinates out of map bounds!\n"; return -1;
        }
        if (!isCellFree(x, y)) {
            std::cout << "[Mediator] Cell (" << x << "," << y << ") is occupied! Choose a free cell.\n"; return -1;
        }

        int costWood = 0, costOre = 0;
        Building::Type bType = Building::Type::Barracks;

        if (type == "Barracks" || type == "barracks") { bType = Building::Type::Barracks; costWood = 100; costOre = 50; }
        else if (type == "Hospital" || type == "hospital") { bType = Building::Type::Hospital; costWood = 150; costOre = 100; }
        else if (type == "Lab" || type == "lab") { bType = Building::Type::Laboratory; costWood = 200; costOre = 150; }
        else if (type == "PowerPlant" || type == "powerplant") { bType = Building::Type::PowerPlant; costWood = 250; costOre = 200; }
        else if (type == "Warehouse" || type == "warehouse") { bType = Building::Type::Warehouse; costWood = 120; costOre = 80; }
        else return -1;

        if (base->getWood() < costWood || base->getOre() < costOre) {
            std::cout << "[Mediator] Not enough resources to build " << type << "!\n"; return -1;
        }

        base->addWood(-costWood);
        base->addOre(-costOre);

        buildings.emplace_back(nextBuildingId, bType, x, y);

        if (logger) {
            std::stringstream ss;
            ss << type << " construction started at (" << x << "," << y << ")";
            logger->log("INFO", "BASE", ss.str());
        }

        std::cout << "[Mediator] Started building " << type << " at (" << x << "," << y << ") [ID: " << nextBuildingId << ", 2 turns left]\n";
        return nextBuildingId++;
    }

    void removeBuilding(int id) {
        auto it = std::remove_if(buildings.begin(), buildings.end(), [id](const Building& b) { return b.id == id; });
        if (it != buildings.end()) buildings.erase(it, buildings.end());
    }

    void researchTech(const std::string& tech) {
        if (labLevel == 0) {
            std::cout << "[Mediator] Need a built Laboratory to research!\n"; return;
        }
        if (isResearchActive(tech)) {
            std::cout << "[Mediator] Research '" << tech << "' is already in progress!\n"; return;
        }

        if (tech == "ArmorUp" && labLevel >= 1 && !armorResearchDone) {
            research.emplace_back("ArmorUp", 2);
            if (logger) logger->log("INFO", "BASE", "research '" + tech + "' started");
            std::cout << "[Mediator] Started research: Armor Up (2 turns left).\n";
        }
        else if (tech == "DamageUp" && labLevel >= 2 && !damageResearchDone) {
            research.emplace_back("DamageUp", 2);
            if (logger) logger->log("INFO", "BASE", "research '" + tech + "' started");
            std::cout << "[Mediator] Started research: Damage Up (2 turns left).\n";
        }
        else if (tech == "SpeedUp" && labLevel >= 3 && !speedResearchDone) {
            research.emplace_back("SpeedUp", 2);
            if (logger) logger->log("INFO", "BASE", "research '" + tech + "' started");
            std::cout << "[Mediator] Started research: Speed Up (2 turns left).\n";
        }
        else {
            std::cout << "[Mediator] Cannot research this yet (Requires higher Lab Level or already completed).\n";
        }
    }
    void allocateResources(const std::string& res, int amount) {
        if (amount <= 0) { std::cout << "[Mediator] Amount must be positive.\n"; return; }
        if (res == "wood") {
            if (!hasBuilding(Building::Type::PowerPlant)) { std::cout << "[Mediator] Need a built PowerPlant to convert Wood to Energy!\n"; return; }
            if (base->getWood() >= amount) {
                base->addWood(-amount); currentEnergy += amount;
                if (currentEnergy > maxEnergy) currentEnergy = maxEnergy;
                std::cout << "[Mediator] Converted " << amount << " Wood into Energy. Current Energy: " << currentEnergy << "/" << maxEnergy << "\n";
            }
            else std::cout << "[Mediator] Not enough Wood!\n";
        }
        else if (res == "ore") {
            if (!hasBuilding(Building::Type::Warehouse)) { std::cout << "[Mediator] Need a built Warehouse to exchange Metal for Wood!\n"; return; }
            if (base->getOre() >= amount) {
                base->addOre(-amount); base->addWood(amount);
                std::cout << "[Mediator] Exchanged " << amount << " Metal into Wood via Warehouse. Current Wood: " << base->getWood() << "/" << base->getMaxResources() << "\n";
            }
            else std::cout << "[Mediator] Not enough Metal!\n";
        }
        else std::cout << "[Mediator] Unknown resource type (use 'wood' or 'ore').\n";
    }
    int produceUnit(const std::string& type, int x, int y) {
        bool nearBarracks = isBuildingNear(Building::Type::Barracks, x, y);
        bool nearBase = (std::abs(base->getX() - x) <= 1 && std::abs(base->getY() - y) <= 1);
        if (!nearBarracks && !nearBase) {
            std::cout << "[Mediator] Can only produce units next to a Barracks or the Base!\n"; return -1;
        }
        std::string realType = type;
        if (type == "infantry") realType = "Berserk";
        if (realType == "Archangel" && labLevel < 4) { std::cout << "[Mediator] Requires Lab Level 4!\n"; return -1; }
        if (realType == "Titan" && labLevel < 5) { std::cout << "[Mediator] Requires Lab Level 5!\n"; return -1; }
        if (base->hasResources(realType)) {
            base->payResources(realType);
            int id = nextUnitId++;
            Unit* u = factory->createUnit(realType, id, x, y);
            if (u) {
                u->setBase(base);
                u->setLogger(logger);
                if (armorResearchDone) u->buffArmor(20);
                if (damageResearchDone) u->buffDamage(30);
                if (speedResearchDone) u->buffSpeed(1);
                if (field->addUnit(u)) {
                    std::cout << "[Mediator] Unit " << realType << " (ID:" << id << ") produced.\n";
                    if (logger) {
                        std::stringstream ss;
                        ss << "Unit " << realType << " (ID=" << id << ") produced at (" << x << "," << y << ")";
                        logger->log("INFO", "BASE", ss.str());
                    }
                    return id;
                }
            }
        }
        std::cout << "[Mediator] Failed to produce unit (check resources or free cell).\n";
        return -1;
    }
    void removeUnit(int id) {
        int idx = findUnitIndex(id);
        if (idx != -1) field->removeUnit(idx);
    }
    void moveUnit(int id, int x, int y) {
        int idx = findUnitIndex(id);
        if (idx == -1) return;
        Unit* u = field->getUnit(idx);
        if (!u->hasMoves()) {
            std::cout << "[Mediator] Unit " << id << " has no movement points left this turn!\n"; return;
        }
        TerrainProxy terrain = field->getTerrainProxy(x, y);
        if (!terrain.isPassable(*u)) {
            std::cout << "[Mediator] Terrain is impassable for " << u->getType() << "!\n"; return;
        }
        if (field->moveUnit(idx, x, y)) {
            u->spendMove(1);
            u->setOrder("Move to (" + std::to_string(x) + "," + std::to_string(y) + ")");
            std::cout << "[Mediator] Unit " << id << " moved to (" << x << "," << y << "). Moves left: " << u->getMovesLeft() << "/" << u->getSpeed() << "\n";
        }
        else std::cout << "[Mediator] Cannot move unit (blocked or out of bounds).\n";
    }
    void undoMoveUnit(int id, int oldX, int oldY) {
        int idx = findUnitIndex(id);
        if (idx != -1) field->moveUnit(idx, oldX, oldY);
    }
    void gatherResources(int id) {
        int idx = findUnitIndex(id);
        if (idx == -1) return;
        Unit* u = field->getUnit(idx);
        TerrainProxy t = field->getTerrainProxy(u->getX(), u->getY());
        std::string tName = t.getName();
        std::string uType = u->getType();
        if (tName == "Forest") {
            int amount = 50;
            if (uType == "BeaverMutant") amount *= 3;
            base->addWood(amount);
            u->setOrder("Gather Wood");
            std::cout << "[Mediator] " << uType << " gathered Wood. Storage: " << base->getWood() << "/" << base->getMaxResources() << "\n";
            if (logger) {
                std::stringstream ss;
                ss << "Unit " << uType << " (ID=" << id << ") gathered wood, +" << amount << " wood";
                logger->log("INFO", "UNIT", ss.str());
            }
        }
        else if (tName == "Mountains") {
            int amount = 30;
            if (uType == "Kobold") amount *= 3;
            base->addOre(amount);
            u->setOrder("Mine Ore");
            std::cout << "[Mediator] " << uType << " mined Metal. Storage: " << base->getOre() << "/" << base->getMaxResources() << "\n";
            if (logger) {
                std::stringstream ss;
                ss << "Unit " << uType << " (ID=" << id << ") mined ore, +" << amount << " ore";
                logger->log("INFO", "UNIT", ss.str());
            }
        }
        else std::cout << "[Mediator] Cannot gather here.\n";
    }
    void undoGather(int id, const std::string& type, int amount) {
        if (type == "wood") base->addWood(-amount);
        if (type == "ore") base->addOre(-amount);
    }
    void healUnit(int id) {
        int idx = findUnitIndex(id);
        if (idx != -1) {
            Unit* u = field->getUnit(idx);
            if (!isBuildingNear(Building::Type::Hospital, u->getX(), u->getY())) {
                std::cout << "[Mediator] Unit must be next to a Hospital to heal!\n"; return;
            }
            u->getHealth().healToMax();
            u->setOrder("Heal at Hospital");
            std::cout << "[Mediator] Unit " << id << " fully healed.\n";
            if (logger) {
                std::stringstream ss;
                ss << "Unit " << u->getType() << " (ID=" << id << ") fully healed.";
                logger->log("INFO", "UNIT", ss.str());
            }
        }
    }
    void attack(int attackerId, int targetId) {
        int aIdx = findUnitIndex(attackerId);
        int dIdx = findUnitIndex(targetId);
        if (aIdx != -1 && dIdx != -1) {
            if (aIdx == dIdx) return;
            Unit* atk = field->getUnit(aIdx);
            Unit* def = field->getUnit(dIdx);
            atk->attackUnit(*def);
            atk->setOrder("Attack Unit ID:" + std::to_string(targetId));
            std::cout << "[Mediator] " << atk->getType() << " attacked " << def->getType() << " (Target HP: " << def->getHealth().getValue() << "/" << def->getHealth().getMaxValue() << ")\n";
        }
        else std::cout << "[Mediator] Attacker or target unit not found!\n";
    }
    void attackBuilding(int attackerId, int buildingId) {
        int aIdx = findUnitIndex(attackerId);
        if (aIdx == -1) { std::cout << "[Mediator] Attacker unit not found!\n"; return; }
        Unit* atk = field->getUnit(aIdx);
        for (auto it = buildings.begin(); it != buildings.end(); ++it) {
            if (it->id == buildingId) {
                int dmg = atk->getAttack();
                it->hp -= dmg;
                if (it->hp < 0) it->hp = 0;
                atk->setOrder("Attack Building ID:" + std::to_string(buildingId));
                std::cout << "[Mediator] " << atk->getType() << " attacked " << it->getTypeName() << " (ID:" << buildingId << ") for " << dmg << " damage! (Building HP: " << it->hp << "/" << it->maxHp << ")\n";
                if (logger) {
                    std::stringstream ss;
                    ss << "Unit " << atk->getType() << " (ID=" << attackerId << ") damaged building " << it->getTypeName() << " for " << dmg << " HP left: " << it->hp;
                    logger->log("INFO", "COMBAT", ss.str());
                }
                if (it->hp == 0) {
                    if (it->type == Building::Type::Warehouse && it->isBuilt) {
                        base->increaseStorageLimit(-1000);
                        std::cout << "[Mediator] Warehouse destroyed! Storage limit decreased to " << base->getMaxResources() << ".\n";
                    }
                    std::cout << "[Mediator] Building " << it->getTypeName() << " (ID:" << buildingId << ") was destroyed!\n";
                    if (logger) {
                        logger->log("ALERT", "BASE", it->getTypeName() + " (ID=" + std::to_string(buildingId) + ") destroyed");
                    }
                    buildings.erase(it);
                }
                return;
            }
        }
        std::cout << "[Mediator] Building with ID " << buildingId << " not found!\n";
    }
    void damageUnit(int id, int dmg) {
        int idx = findUnitIndex(id);
        if (idx != -1) {
            field->getUnit(idx)->takeDamage(dmg);
        }
        else {
            std::cout << "[Mediator] Unit with ID " << id << " not found!\n";
        }
    }
    void printStatus() {
        int maxRes = base->getMaxResources();
        std::cout << "\n=== GAME STATUS (TURN " << currentTurn << ") ===\n";
        std::cout << "Resources: " << base->getWood() << "/" << maxRes << " Wood, " << base->getOre() << "/" << maxRes << " Metal, " << base->getGold() << "/" << maxRes << " Gold\n";
        std::cout << "Energy: " << currentEnergy << "/" << maxEnergy << "\n";
        std::cout << "Lab Level: " << labLevel << "/5\n";
        std::cout << "Completed Research: Armor[" << (armorResearchDone ? "X" : " ") << "] Damage[" << (damageResearchDone ? "X" : " ") << "] Speed[" << (speedResearchDone ? "X" : " ") << "]\n";
        std::cout << "Active Research (" << research.size() << "):\n";
        for (const auto& r : research) {
            std::cout << "  - " << r.name << " (" << r.turnsLeft << " turns left)\n";
        }
        std::cout << "Units (" << field->size() << "):\n";
        for (std::size_t i = 0; i < field->size(); ++i) {
            Unit* u = field->getUnit(i);
            std::cout << "  - ID:" << u->getId() << " " << u->getType() << " HP:" << u->getHealth().getValue() << "/" << u->getHealth().getMaxValue()
                << " ARM:" << u->getArmor() << " ATK:" << u->getAttack() << " MOVES:" << u->getMovesLeft() << "/" << u->getSpeed()
                << " ORDER:[" << u->getOrder() << "] (" << u->getX() << "," << u->getY() << ")\n";
        }
        std::cout << "Buildings (" << buildings.size() << "):\n";
        for (auto& b : buildings) {
            std::cout << "  - " << b.getTypeName() << " (ID:" << b.id << ") HP:" << b.hp << "/" << b.maxHp
                << " at (" << b.x << "," << b.y << ") " << (b.isBuilt ? "[BUILT]" : "[BUILDING: " + std::to_string(b.buildTimeLeft) + " turns left]") << "\n";
        }
        std::cout << "==============================\n";
    }
    int getUnitX(int id) { int i = findUnitIndex(id); return i != -1 ? field->getUnit(i)->getX() : -1; }
    int getUnitY(int id) { int i = findUnitIndex(id); return i != -1 ? field->getUnit(i)->getY() : -1; }
    void saveGame(const std::string& filename) {
        GameMemento memento = createMemento();
        if (GameSaver::save(memento, filename)) {
            if (logger) logger->log("INFO", "SAVE", "Game saved to " + filename);
        }
    }

    void loadGame(const std::string& filename) {
        try {
            GameMemento memento = GameLoader::load(filename);
            restore(memento);
            if (logger) logger->log("INFO", "LOAD", "Game loaded from " + filename);
        }
        catch (const std::exception& e) {
            std::cout << "[Loader] Load aborted: " << e.what() << "\n";
            if (logger) logger->log("ERROR", "LOAD", std::string("Failed to load ") + filename + ": " + e.what());
        }
    }

    GameMemento createMemento() const {
        BaseData baseDto;
        baseDto.x = base->getX();
        baseDto.y = base->getY();
        baseDto.health = base->getHealth();
        baseDto.defenseLevel = 10;
        baseDto.maxUnits = base->getMaxUnits();
        baseDto.currentUnits = base->getCurrentUnits();
        baseDto.wood = base->getWood();
        baseDto.metal = base->getOre();
        baseDto.gold = base->getGold();
        baseDto.maxResources = base->getMaxResources();
        baseDto.energy = currentEnergy;
        baseDto.maxEnergy = maxEnergy;

        for (const auto& b : buildings) {
            BuildingData bd;
            bd.id = b.id;
            bd.type = static_cast<int>(b.type);
            bd.health = b.hp;
            bd.maxHealth = b.maxHp;
            bd.x = b.x;
            bd.y = b.y;
            bd.level = 1;
            bd.isBuilt = b.isBuilt;
            bd.buildProgress = b.buildTimeLeft;
            baseDto.buildings.push_back(bd);
        }

        std::vector<UnitData> unitsDto;
        for (std::size_t i = 0; i < field->size(); ++i) {
            Unit* u = field->getUnit(i);
            UnitData ud;
            ud.id = u->getId();
            ud.type = u->getType();
            ud.health = u->getHealth().getValue();
            ud.maxHealth = u->getHealth().getMaxValue();
            ud.attack = u->getAttack();
            ud.armor = u->getArmor();
            ud.speed = u->getSpeed();
            ud.x = u->getX();
            ud.y = u->getY();
            ud.currentOrder = u->getOrder();
            ud.actionPoints = u->getMovesLeft();
            ud.state = u->getHealth().isZero() ? "Dead" : "Alive";
            unitsDto.push_back(ud);
        }

        MapData mapDto;
        mapDto.width = field->getWidth();
        mapDto.height = field->getHeight();
        mapDto.terrainTypes.assign(mapDto.height, std::vector<int>(mapDto.width, 0));
        for (int y = 0; y < mapDto.height; ++y) {
            for (int x = 0; x < mapDto.width; ++x) {
                std::string tName = field->getTerrainAt(x, y)->getName();
                int code = 0;
                if (tName == "Forest") code = 1;
                else if (tName == "Mountains") code = 2;
                else if (tName == "Swamp") code = 3;
                mapDto.terrainTypes[y][x] = code;
            }
        }

        std::vector<NeutralObjectData> objectsDto;
        for (const auto& pair : field->getObjects()) {
            NeutralObjectData nod;
            nod.type = pair.second->getType();
            nod.x = pair.first.first;
            nod.y = pair.first.second;
            nod.isUsed = false;
            nod.charges = 1;
            objectsDto.push_back(nod);
        }

        GameProgressData progressDto;
        progressDto.turnNumber = currentTurn;
        progressDto.labLevel = labLevel;
        progressDto.nextUnitId = nextUnitId;
        progressDto.nextBuildingId = nextBuildingId;
        progressDto.armorResearchDone = armorResearchDone;
        progressDto.damageResearchDone = damageResearchDone;
        progressDto.speedResearchDone = speedResearchDone;
        for (const auto& r : research) {
            progressDto.activeResearch.emplace_back(r.name, r.turnsLeft);
        }

        return GameMemento(std::move(unitsDto), std::move(baseDto), std::move(mapDto),
            std::move(objectsDto), std::move(progressDto));
    }

    void restore(const GameMemento& memento) {
        base->clearUnits();
        field->clearAll();
        buildings.clear();
        research.clear();

        const auto& baseDto = memento.getBaseData();
        base->restoreState(baseDto.health, baseDto.maxUnits, baseDto.gold,
            baseDto.metal, baseDto.wood, baseDto.maxResources);
        currentEnergy = baseDto.energy;
        maxEnergy = baseDto.maxEnergy;

        for (const auto& bd : baseDto.buildings) {
            Building b(bd.id, static_cast<Building::Type>(bd.type), bd.x, bd.y);
            b.hp = bd.health;
            b.maxHp = bd.maxHealth;
            b.isBuilt = bd.isBuilt;
            b.buildTimeLeft = bd.buildProgress;
            buildings.push_back(b);
        }

        const auto& progDto = memento.getGameProgressData();
        currentTurn = progDto.turnNumber;
        labLevel = progDto.labLevel;
        nextUnitId = progDto.nextUnitId;
        nextBuildingId = progDto.nextBuildingId;
        armorResearchDone = progDto.armorResearchDone;
        damageResearchDone = progDto.damageResearchDone;
        speedResearchDone = progDto.speedResearchDone;

        for (const auto& r : progDto.activeResearch) {
            research.emplace_back(r.first, r.second);
        }

        for (const auto& ud : memento.getUnitsData()) {
            Unit* u = factory->createUnit(ud.type, ud.id, ud.x, ud.y);
            if (u) {
                u->setBase(base);
                u->setLogger(logger);
                u->restoreStats(ud.health, ud.maxHealth, ud.armor, ud.attack, ud.speed, ud.actionPoints, ud.currentOrder);
                if (field->addUnit(u)) {
                    base->registerUnit(u);
                }
            }
        }

        const auto& mapDto = memento.getMapData();
        for (int y = 0; y < mapDto.height; ++y) {
            for (int x = 0; x < mapDto.width; ++x) {
                int code = mapDto.terrainTypes[y][x];
                if (code == 1) field->setTerrain(x, y, std::make_shared<Forest>());
                else if (code == 2) field->setTerrain(x, y, std::make_shared<Mountains>());
                else if (code == 3) field->setTerrain(x, y, std::make_shared<Swamp>());
                else field->setTerrain(x, y, std::make_shared<Plains>());
            }
        }

        for (const auto& nod : memento.getNeutralObjectsData()) {
            if (nod.type == "Altar") field->addObject(nod.x, nod.y, std::make_unique<Altar>());
            else if (nod.type == "EnergySource") field->addObject(nod.x, nod.y, std::make_unique<EnergySource>());
            else if (nod.type == "Trap") field->addObject(nod.x, nod.y, std::make_unique<Trap>());
            else if (nod.type == "TreasureChest") field->addObject(nod.x, nod.y, std::make_unique<TreasureChest>());
            else if (nod.type == "Castle") field->addObject(nod.x, nod.y, std::make_unique<Castle>());
        }

        std::cout << "[Mediator] Game state successfully restored!\n";
    }
};
