#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

namespace cw {

struct HotkeyConfig {
    int attach{};
    int godMode{};
    int infiniteStamina{};
    int noRSkillCooldown{};
    int freeCrafting{};
    int freezeTime{};
    int peaceful{};
    int killAura{};
    int teleportSaved{};
};

struct TrainerConfig {
    std::string gameDirectory = R"(D:\CubeWorld\CubeWorld_BETA\Cube World)";
    bool autoAttach = true;
    bool confirmation = true;
    bool godMode = false;
    bool lockHealth = false;
    bool lockMana = false;
    bool infiniteStamina = false;
    bool infiniteAmmo = false;
    bool peaceful = false;
    bool killAura = false;
    bool freezeTime = false;
    bool syncEquipmentRegion = false;
    bool syncSpecialItemRegion = false;
    bool equipAnythingPatch = false;
    bool regionSpawnPatch = false;
    bool noRSkillCooldownPatch = false;
    bool freeCraftingPatch = false;
    float healthValue = 1000.0f;
    float manaValue = 1.0f;
    float staminaValue = 1.0f;
    float timeOfDay = 43'200'000.0f;
    float timeScale = 1.0f;
    float auraRadiusBlocks = 12.0f;
    float teleportStepBlocks = 10.0f;
    double savedX = 0.0;
    double savedY = 0.0;
    double savedZ = 0.0;
    HotkeyConfig hotkeys;

    bool load(const std::filesystem::path& file, std::string& error);
    bool save(const std::filesystem::path& file, std::string& error) const;
};

} // namespace cw
