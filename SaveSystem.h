#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <sstream>
#include <cstdint>
#include <stdexcept>
#include <algorithm>
#include <iomanip>
#include <cctype>

struct UnitData {
    int id = 0;
    std::string type;
    int health = 0;
    int maxHealth = 0;
    int attack = 0;
    int armor = 0;
    int speed = 1;
    int x = 0;
    int y = 0;
    std::string currentOrder;
    int actionPoints = 0;
    std::string state;
};

struct BuildingData {
    int id = 0;
    int type = 0;
    int health = 0;
    int maxHealth = 0;
    int x = 0;
    int y = 0;
    int level = 1;
    bool isBuilt = false;
    int buildProgress = 0;
};

struct BaseData {
    int x = 0;
    int y = 0;
    int health = 0;
    int defenseLevel = 0;
    int maxUnits = 0;
    int currentUnits = 0;
    int wood = 0;
    int metal = 0;
    int gold = 0;
    int maxResources = 1500;
    int energy = 0;
    int maxEnergy = 200;
    std::vector<BuildingData> buildings;
};

struct MapData {
    int width = 0;
    int height = 0;
    std::vector<std::vector<int>> terrainTypes;
};

struct NeutralObjectData {
    std::string type;
    int x = 0;
    int y = 0;
    bool isUsed = false;
    int charges = 1;
};

struct GameProgressData {
    std::vector<std::pair<std::string, int>> activeResearch;
    int labLevel = 0;
    bool armorResearchDone = false;
    bool damageResearchDone = false;
    bool speedResearchDone = false;
    int nextUnitId = 1;
    int nextBuildingId = 1;
    int turnNumber = 1;
    std::vector<std::string> activeMissions;
};

class GameMemento {
private:
    std::string signature = "GAME_SAVE_V1";
    int version = 1;
    uint32_t checksum = 0;

    std::vector<UnitData> unitsData;
    BaseData baseData;
    MapData mapData;
    std::vector<NeutralObjectData> neutralObjectsData;
    GameProgressData gameProgressData;

public:
    GameMemento() = default;

    GameMemento(std::vector<UnitData> units, BaseData base, MapData map,
        std::vector<NeutralObjectData> objects, GameProgressData progress,
        int ver = 1)
        : version(ver), unitsData(std::move(units)), baseData(std::move(base)),
        mapData(std::move(map)), neutralObjectsData(std::move(objects)),
        gameProgressData(std::move(progress)) {
    }

    const std::string& getSignature() const { return signature; }
    int getVersion() const { return version; }
    uint32_t getChecksum() const { return checksum; }
    void setChecksum(uint32_t crc) { checksum = crc; }
    void setSignature(const std::string& sig) { signature = sig; }
    void setVersion(int ver) { version = ver; }

    const std::vector<UnitData>& getUnitsData() const { return unitsData; }
    const BaseData& getBaseData() const { return baseData; }
    const MapData& getMapData() const { return mapData; }
    const std::vector<NeutralObjectData>& getNeutralObjectsData() const { return neutralObjectsData; }
    const GameProgressData& getGameProgressData() const { return gameProgressData; }
};

class MementoSerializer {
private:
    static std::string quoteStr(const std::string& s) {
        std::string out = "\"";
        for (char c : s) {
            if (c == '"') out += "\\\"";
            else if (c == '\\') out += "\\\\";
            else if (c == '\n') out += "\\n";
            else out += c;
        }
        out += "\"";
        return out;
    }

    static std::string extractBlock(const std::string& json, const std::string& key, char openChar, char closeChar) {
        std::string searchKey = "\"" + key + "\"";
        size_t keyPos = json.find(searchKey);
        if (keyPos == std::string::npos) throw std::runtime_error("Missing JSON key: " + key);
        size_t start = json.find(openChar, keyPos + searchKey.size());
        if (start == std::string::npos) throw std::runtime_error("Malformed JSON block for key: " + key);

        int depth = 0;
        bool inQuotes = false;
        for (size_t i = start; i < json.size(); ++i) {
            if (json[i] == '"' && (i == 0 || json[i - 1] != '\\')) inQuotes = !inQuotes;
            if (!inQuotes) {
                if (json[i] == openChar) depth++;
                else if (json[i] == closeChar) {
                    depth--;
                    if (depth == 0) return json.substr(start, i - start + 1);
                }
            }
        }
        throw std::runtime_error("Unclosed JSON block for key: " + key);
    }

    static int getInt(const std::string& obj, const std::string& key) {
        std::string searchKey = "\"" + key + "\"";
        size_t pos = obj.find(searchKey);
        if (pos == std::string::npos) throw std::runtime_error("Missing int field: " + key);
        size_t colon = obj.find(':', pos + searchKey.size());
        if (colon == std::string::npos) throw std::runtime_error("Invalid format for field: " + key);
        try {
            return std::stoi(obj.substr(colon + 1));
        }
        catch (...) {
            throw std::runtime_error("Type mismatch (expected int) for field: " + key);
        }
    }

    static bool getBool(const std::string& obj, const std::string& key) {
        std::string searchKey = "\"" + key + "\"";
        size_t pos = obj.find(searchKey);
        if (pos == std::string::npos) throw std::runtime_error("Missing bool field: " + key);
        size_t colon = obj.find(':', pos + searchKey.size());
        size_t valStart = obj.find_first_not_of(" \t\r\n", colon + 1);
        if (valStart == std::string::npos) throw std::runtime_error("Missing bool value for field: " + key);
        if (obj.compare(valStart, 4, "true") == 0) return true;
        if (obj.compare(valStart, 5, "false") == 0) return false;
        throw std::runtime_error("Type mismatch (expected bool) for field: " + key);
    }

    static std::string getString(const std::string& obj, const std::string& key) {
        std::string searchKey = "\"" + key + "\"";
        size_t pos = obj.find(searchKey);
        if (pos == std::string::npos) throw std::runtime_error("Missing string field: " + key);
        size_t colon = obj.find(':', pos + searchKey.size());
        size_t q1 = obj.find('"', colon + 1);
        if (q1 == std::string::npos) throw std::runtime_error("Type mismatch (expected string) for field: " + key);
        size_t q2 = q1 + 1;
        while (q2 < obj.size()) {
            if (obj[q2] == '"' && obj[q2 - 1] != '\\') break;
            q2++;
        }
        if (q2 >= obj.size()) throw std::runtime_error("Unclosed string for field: " + key);
        return obj.substr(q1 + 1, q2 - q1 - 1);
    }

    static std::vector<std::string> splitObjects(const std::string& arrayStr) {
        std::vector<std::string> items;
        int depth = 0;
        size_t start = std::string::npos;
        bool inQuotes = false;
        for (size_t i = 0; i < arrayStr.size(); ++i) {
            if (arrayStr[i] == '"' && (i == 0 || arrayStr[i - 1] != '\\')) inQuotes = !inQuotes;
            if (!inQuotes) {
                if (arrayStr[i] == '{') {
                    if (depth == 0) start = i;
                    depth++;
                }
                else if (arrayStr[i] == '}') {
                    depth--;
                    if (depth == 0 && start != std::string::npos) {
                        items.push_back(arrayStr.substr(start, i - start + 1));
                    }
                }
            }
        }
        return items;
    }

public:
    static std::string serializeToJson(const GameMemento& m) {
        std::ostringstream ss;
        const auto& b = m.getBaseData();
        const auto& map = m.getMapData();
        const auto& prog = m.getGameProgressData();

        ss << "{\n";
        ss << "  \"baseData\": {\n";
        ss << "    \"x\": " << b.x << ", \"y\": " << b.y << ", \"health\": " << b.health;
        ss << ", \"defenseLevel\": " << b.defenseLevel << ", \"maxUnits\": " << b.maxUnits;
        ss << ", \"currentUnits\": " << b.currentUnits << ", \"wood\": " << b.wood;
        ss << ", \"metal\": " << b.metal << ", \"gold\": " << b.gold;
        ss << ", \"maxResources\": " << b.maxResources << ", \"energy\": " << b.energy;
        ss << ", \"maxEnergy\": " << b.maxEnergy << ",\n";
        ss << "    \"buildings\": [\n";
        for (size_t i = 0; i < b.buildings.size(); ++i) {
            const auto& bld = b.buildings[i];
            ss << "      {\"id\": " << bld.id << ", \"type\": " << bld.type;
            ss << ", \"health\": " << bld.health << ", \"maxHealth\": " << bld.maxHealth;
            ss << ", \"x\": " << bld.x << ", \"y\": " << bld.y << ", \"level\": " << bld.level;
            ss << ", \"isBuilt\": " << (bld.isBuilt ? "true" : "false");
            ss << ", \"buildProgress\": " << bld.buildProgress << "}";
            ss << (i + 1 < b.buildings.size() ? "," : "") << "\n";
        }
        ss << "    ]\n";
        ss << "  },\n";

        ss << "  \"unitsData\": [\n";
        const auto& units = m.getUnitsData();
        for (size_t i = 0; i < units.size(); ++i) {
            const auto& u = units[i];
            ss << "    {\"id\": " << u.id << ", \"type\": " << quoteStr(u.type);
            ss << ", \"health\": " << u.health << ", \"maxHealth\": " << u.maxHealth;
            ss << ", \"attack\": " << u.attack << ", \"armor\": " << u.armor;
            ss << ", \"speed\": " << u.speed << ", \"x\": " << u.x << ", \"y\": " << u.y;
            ss << ", \"currentOrder\": " << quoteStr(u.currentOrder);
            ss << ", \"actionPoints\": " << u.actionPoints;
            ss << ", \"state\": " << quoteStr(u.state) << "}";
            ss << (i + 1 < units.size() ? "," : "") << "\n";
        }
        ss << "  ],\n";

        ss << "  \"mapData\": {\n";
        ss << "    \"width\": " << map.width << ", \"height\": " << map.height << ",\n";
        ss << "    \"terrainTypes\": [\n";
        for (int y = 0; y < map.height; ++y) {
            ss << "      [";
            for (int x = 0; x < map.width; ++x) {
                ss << map.terrainTypes[y][x] << (x + 1 < map.width ? ", " : "");
            }
            ss << "]" << (y + 1 < map.height ? "," : "") << "\n";
            ss << "    ]\n";
            ss << "  },\n";

            ss << "  \"neutralObjectsData\": [\n";
            const auto& objs = m.getNeutralObjectsData();
            for (size_t i = 0; i < objs.size(); ++i) {
                const auto& o = objs[i];
                ss << "    {\"type\": " << quoteStr(o.type) << ", \"x\": " << o.x;
                ss << ", \"y\": " << o.y << ", \"isUsed\": " << (o.isUsed ? "true" : "false");
                ss << ", \"charges\": " << o.charges << "}";
                ss << (i + 1 < objs.size() ? "," : "") << "\n";
            }
            ss << "  ],\n";

            ss << "  \"gameProgressData\": {\n";
            ss << "    \"turnNumber\": " << prog.turnNumber << ", \"labLevel\": " << prog.labLevel;
            ss << ", \"nextUnitId\": " << prog.nextUnitId << ", \"nextBuildingId\": " << prog.nextBuildingId;
            ss << ", \"armorResearchDone\": " << (prog.armorResearchDone ? "true" : "false");
            ss << ", \"damageResearchDone\": " << (prog.damageResearchDone ? "true" : "false");
            ss << ", \"speedResearchDone\": " << (prog.speedResearchDone ? "true" : "false") << ",\n";
            ss << "    \"currentResearch\": [\n";
            for (size_t i = 0; i < prog.activeResearch.size(); ++i) {
                ss << "      {\"name\": " << quoteStr(prog.activeResearch[i].first);
                ss << ", \"researchProgress\": " << prog.activeResearch[i].second << "}";
                ss << (i + 1 < prog.activeResearch.size() ? "," : "") << "\n";
            }
            ss << "    ]\n";
            ss << "  }\n";
            ss << "}";
            return ss.str();
        }
    }
        static GameMemento deserializeFromJson(const std::string & json, int version, uint32_t checksum) {
            if (json.empty() || json.front() != '{' || json.back() != '}') {
                throw std::runtime_error("Corrupted JSON structure.");
            }
            std::string baseBlock = extractBlock(json, "baseData", '{', '}');
            BaseData base;
            base.x = getInt(baseBlock, "x");
            base.y = getInt(baseBlock, "y");
            base.health = getInt(baseBlock, "health");
            base.defenseLevel = getInt(baseBlock, "defenseLevel");
            base.maxUnits = getInt(baseBlock, "maxUnits");
            base.currentUnits = getInt(baseBlock, "currentUnits");
            base.wood = getInt(baseBlock, "wood");
            base.metal = getInt(baseBlock, "metal");
            base.gold = getInt(baseBlock, "gold");
            base.maxResources = getInt(baseBlock, "maxResources");
            base.energy = getInt(baseBlock, "energy");
            base.maxEnergy = getInt(baseBlock, "maxEnergy");
            std::string bldArr = extractBlock(baseBlock, "buildings", '[', ']');
            for (const auto& item : splitObjects(bldArr)) {
                BuildingData bd;
                bd.id = getInt(item, "id");
                bd.type = getInt(item, "type");
                bd.health = getInt(item, "health");
                bd.maxHealth = getInt(item, "maxHealth");
                bd.x = getInt(item, "x");
                bd.y = getInt(item, "y");
                bd.level = getInt(item, "level");
                bd.isBuilt = getBool(item, "isBuilt");
                bd.buildProgress = getInt(item, "buildProgress");
                base.buildings.push_back(bd);
            }
            std::vector<UnitData> units;
            std::string unitsArr = extractBlock(json, "unitsData", '[', ']');
            for (const auto& item : splitObjects(unitsArr)) {
                UnitData ud;
                ud.id = getInt(item, "id");
                ud.type = getString(item, "type");
                ud.health = getInt(item, "health");
                ud.maxHealth = getInt(item, "maxHealth");
                ud.attack = getInt(item, "attack");
                ud.armor = getInt(item, "armor");
                ud.speed = getInt(item, "speed");
                ud.x = getInt(item, "x");
                ud.y = getInt(item, "y");
                ud.currentOrder = getString(item, "currentOrder");
                ud.actionPoints = getInt(item, "actionPoints");
                ud.state = getString(item, "state");
                units.push_back(ud);
            }
            std::string mapBlock = extractBlock(json, "mapData", '{', '}');
            MapData map;
            map.width = getInt(mapBlock, "width");
            map.height = getInt(mapBlock, "height");
            std::string terrainBlock = extractBlock(mapBlock, "terrainTypes", '[', ']');
            map.terrainTypes.assign(map.height, std::vector(map.width, 0));
            std::string digitsOnly;
            for (char c : terrainBlock) {
                if (std::isdigit(static_cast<unsigned char>(c)) || c == '-') digitsOnly += c;
                else digitsOnly += ' ';
            }
            std::stringstream tss(digitsOnly);
            for (int y = 0; y < map.height; ++y) {
                for (int x = 0; x < map.width; ++x) {
                    if (!(tss >> map.terrainTypes[y][x])) {
                        throw std::runtime_error("Invalid map dimensions or terrain data.");
                    }
                }
            }
            std::vector<NeutralObjectData> objects;
            std::string objArr = extractBlock(json, "neutralObjectsData", '[', ']');
            for (const auto& item : splitObjects(objArr)) {
                NeutralObjectData nod;
                nod.type = getString(item, "type");
                nod.x = getInt(item, "x");
                nod.y = getInt(item, "y");
                nod.isUsed = getBool(item, "isUsed");
                nod.charges = getInt(item, "charges");
                objects.push_back(nod);
            }
            std::string progBlock = extractBlock(json, "gameProgressData", '{', '}');
            GameProgressData prog;
            prog.turnNumber = getInt(progBlock, "turnNumber");
            prog.labLevel = getInt(progBlock, "labLevel");
            prog.nextUnitId = getInt(progBlock, "nextUnitId");
            prog.nextBuildingId = getInt(progBlock, "nextBuildingId");
            prog.armorResearchDone = getBool(progBlock, "armorResearchDone");
            prog.damageResearchDone = getBool(progBlock, "damageResearchDone");
            prog.speedResearchDone = getBool(progBlock, "speedResearchDone");
            std::string resArr = extractBlock(progBlock, "currentResearch", '[', ']');
            for (const auto& item : splitObjects(resArr)) {
                prog.activeResearch.emplace_back(getString(item, "name"), getInt(item, "researchProgress"));
            }
            GameMemento m(std::move(units), std::move(base), std::move(map), std::move(objects), std::move(prog), version);
            m.setChecksum(checksum);
            return m;
        }
    };

class FileValidator {
public:
    static constexpr const char* EXPECTED_SIGNATURE = "GAME_SAVE_V1";
    static constexpr int SUPPORTED_VERSION = 1;
    static uint32_t calculateCRC32(const std::string& data) {
        uint32_t crc = 0xFFFFFFFF;
        for (unsigned char c : data) {
            crc ^= c;
            for (int i = 0; i < 8; ++i) {
                if (crc & 1) crc = (crc >> 1) ^ 0xEDB88320;
                else crc >>= 1;
            }
        }
        return ~crc;
    }
    static bool validateSignature(std::istream& stream) {
        std::string sig;
        if (!std::getline(stream, sig)) return false;
        if (!sig.empty() && sig.back() == '\r') sig.pop_back();
        if (sig != EXPECTED_SIGNATURE) {
            std::cout << "[Validator] Error: Invalid file signature!\n";
            return false;
        }
        return true;
    }
    static bool validateVersion(std::istream& stream) {
        int ver = 0;
        if (!(stream >> ver)) {
            std::cout << "[Validator] Error: Missing or invalid version format!\n";
            return false;
        }
        stream.ignore(1000, '\n');
        if (ver != SUPPORTED_VERSION) {
            std::cout << "[Validator] Error: Unsupported save version (" << ver << ")!\n";
            return false;
        }
        return true;
    }
    static bool validateChecksum(std::istream& stream) {
        uint32_t expectedCrc = 0;
        if (!(stream >> expectedCrc)) {
            std::cout << "[Validator] Error: Missing checksum!\n";
            return false;
        }
        stream.ignore(1000, '\n');
        std::ostringstream ss;
        ss << stream.rdbuf();
        std::string payload = ss.str();
        uint32_t actualCrc = calculateCRC32(payload);
        if (actualCrc != expectedCrc) {
            std::cout << "[Validator] Error: Checksum mismatch! (Expected: "
                << expectedCrc << ", Got: " << actualCrc << ")\n";
            return false;
        }
        return true;
    }
    static bool validate(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cout << "[Validator] Error: Cannot open file " << filename << "\n";
            return false;
        }
        return validateSignature(file) && validateVersion(file) && validateChecksum(file);
    }
};
class GameSaver {
public:
    static bool save(GameMemento& memento, const std::string& filename) {
        std::string jsonPayload = MementoSerializer::serializeToJson(memento);
        uint32_t crc = FileValidator::calculateCRC32(jsonPayload);
        memento.setChecksum(crc);
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cout << "[Saver] Failed to open file for writing: " << filename << "\n";
            return false;
        }
        file << memento.getSignature() << "\n";
        file << memento.getVersion() << "\n";
        file << memento.getChecksum() << "\n";
        file << jsonPayload;
        if (!file.good()) {
            std::cout << "[Saver] Write error occurred!\n";
            return false;
        }
        std::cout << "[Saver] Game successfully saved to " << filename << "\n";
        return true;
    }
};
class GameLoader {
public:
    static GameMemento load(const std::string& filename) {
        if (!FileValidator::validate(filename)) {
            throw std::runtime_error("File validation failed for: " + filename);
        }
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open file: " + filename);
        }
        std::string sig;
        int version = 0;
        uint32_t checksum = 0;
        std::getline(file, sig);
        file >> version;
        file >> checksum;
        file.ignore(1000, '\n');
        std::ostringstream ss;
        ss << file.rdbuf();
        std::string jsonPayload = ss.str();
        std::cout << "[Loader] File successfully validated.\n";
        return MementoSerializer::deserializeFromJson(jsonPayload, version, checksum);
    }
};