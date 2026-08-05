#pragma once

#include "GameLayout.h"
#include "ItemDatabase.h"
#include "Logger.h"
#include "PatchManager.h"
#include "ProcessMemory.h"
#include "TrainerConfig.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace cw {

struct PlayerSnapshot {
    bool valid{};
    std::string name;
    std::uint32_t race{};
    std::uint8_t classType{};
    std::int8_t specialization{};
    float health{};
    float mana{};
    float stamina{};
    std::uint32_t level{};
    std::int32_t experience{};
    std::int32_t gold{};
    layout::Vec2i region{};
    layout::Vec3i64 rawPosition{};
    double blockX{};
    double blockY{};
    double blockZ{};
    std::int32_t worldDay{};
    float worldTime{};
};

struct PointerSnapshot {
    std::uint64_t gamePointerStorage{};
    std::uint64_t game{};
    std::uint64_t world{};
    std::uint64_t player{};
    std::uint64_t appearanceGenerator{};
    std::uint64_t regionResolver{};
    bool signatureVerified{};
    std::string profileName;
};

struct SpecialLocation {
    std::int32_t landmarkType{};
    std::int32_t markerType{};
    std::string name;
    layout::Vec2i region{};
    std::int32_t blockX{};
    std::int32_t blockY{};
    std::int32_t blockZ{};
    double distanceBlocks{};
};

struct InventorySlot {
    std::size_t tab{};
    std::size_t index{};
    std::uint64_t address{};
    layout::ItemStackRaw stack{};
};

struct EquipmentSlot {
    std::size_t index{};
    std::string name;
    std::uint64_t address{};
    layout::ItemRaw item{};
};

struct AppearanceSource {
    std::uint64_t address{};
    std::string name;
    std::uint32_t race{};
    std::uint8_t classType{};
    std::int8_t specialization{};
    double distanceBlocks{};
    layout::AppearanceRaw appearance{};
};

class TrainerEngine {
public:
    TrainerEngine(
        Logger& logger,
        const std::filesystem::path& applicationDirectory);

    bool initialize();
    bool attach(bool reportMissingProcess = true);
    void detach();
    bool rescan();
    void update(float deltaSeconds);

    [[nodiscard]] bool attached() const { return memory_.attached(); }
    [[nodiscard]] const PlayerSnapshot& player() const { return player_; }
    [[nodiscard]] const PointerSnapshot& pointers() const { return pointers_; }
    [[nodiscard]] const std::vector<InventorySlot>& inventory() const { return inventory_; }
    [[nodiscard]] const std::vector<EquipmentSlot>& equipment() const { return equipment_; }
    [[nodiscard]] const std::vector<AppearanceSource>& appearanceSources() const {
        return appearanceSources_;
    }
    [[nodiscard]] const std::vector<SpecialLocation>& specialLocations() const {
        return specialLocations_;
    }
    [[nodiscard]] const std::string& lastError() const { return lastError_; }
    [[nodiscard]] const ProcessMemory& memory() const { return memory_; }
    [[nodiscard]] PatchManager& patches() { return patches_; }
    [[nodiscard]] const PatchManager& patches() const { return patches_; }
    [[nodiscard]] ItemDatabase& items() { return items_; }
    [[nodiscard]] const ItemDatabase& items() const { return items_; }
    [[nodiscard]] TrainerConfig& config() { return config_; }
    [[nodiscard]] const TrainerConfig& config() const { return config_; }

    bool refreshInventory();
    bool refreshEquipment();
    bool writeInventorySlot(std::size_t visibleIndex, const layout::ItemRaw& item, int quantity);
    bool appendInventoryItem(std::size_t tab, const layout::ItemRaw& item, int quantity);
    bool writeEquipmentSlot(std::size_t slot, const layout::ItemRaw& item);

    bool setHealth(float value);
    bool setMana(float value);
    bool setStamina(float value);
    bool setLevel(std::uint32_t value);
    bool setExperience(std::int32_t value);
    bool setGold(std::int32_t value);
    bool setPlayerClass(std::uint8_t classType, std::int8_t specialization);
    bool setPlayerRace(std::uint32_t race);
    bool readPlayerAppearance(layout::AppearanceRaw& output);
    bool writePlayerAppearance(const layout::AppearanceRaw& value);
    bool refreshAppearanceSources();
    bool refreshSpecialLocations();
    bool teleportToSpecialLocation(std::size_t index);
    bool setWorldTime(float milliseconds);
    bool teleportBlocks(double x, double y, double z);
    bool nudgeBlocks(double dx, double dy, double dz);
    void saveCurrentPosition();
    bool teleportSavedPosition();

    bool applyEquipAnything(bool enabled);
    bool applyRegionSpawnPatch(bool enabled);
    bool applyNoRSkillCooldown(bool enabled);
    bool applyFreeCrafting(bool enabled);
    bool saveConfig();
    bool loadConfig();
    bool rebuildItemDatabase();
    bool launchGame();
    void setHotkeyCaptureActive(bool active);

    [[nodiscard]] std::filesystem::path configFile() const;
    [[nodiscard]] std::filesystem::path cacheFile() const;

private:
    bool resolvePointers();
    bool refreshPointerChain();
    void applyConfiguredPatches();
    bool refreshPlayer();
    std::vector<std::uint64_t> enumerateCreatures(std::size_t maximum = 2048) const;
    void applyContinuousFeatures(float deltaSeconds);
    void applyCreatureFeatures();
    void replenishAmmo();
    void syncEquipmentRegions();
    void syncSpecialItemRegions();
    void processHotkeys();
    bool hotkeyPressed(int virtualKey);
    void setError(std::string error);

    Logger& logger_;
    std::filesystem::path applicationDirectory_;
    ProcessMemory memory_;
    PatchManager patches_;
    ItemDatabase items_;
    TrainerConfig config_;
    PlayerSnapshot player_;
    PointerSnapshot pointers_;
    std::vector<InventorySlot> inventory_;
    std::vector<EquipmentSlot> equipment_;
    std::vector<AppearanceSource> appearanceSources_;
    std::vector<SpecialLocation> specialLocations_;
    std::string lastError_;
    std::unordered_map<int, bool> hotkeyState_;
    float autoAttachTimer_{};
    float snapshotTimer_{};
    float creatureTimer_{};
    float inventoryTimer_{};
    float regionSyncTimer_{};
    float virtualWorldTime_{};
    bool virtualTimeInitialized_{};
    bool hotkeyCaptureActive_{};
};

} // namespace cw
