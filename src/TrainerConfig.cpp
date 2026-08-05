#include "TrainerConfig.h"

#include <nlohmann/json.hpp>

#include <fstream>

namespace cw {
namespace {

using json = nlohmann::json;

template <typename T>
void readIfPresent(const json& object, const char* key, T& output) {
    const auto found = object.find(key);
    if (found != object.end() && !found->is_null()) {
        found->get_to(output);
    }
}

} // namespace

bool TrainerConfig::load(const std::filesystem::path& file, std::string& error) {
    try {
        std::ifstream input(file, std::ios::binary);
        if (!input) {
            error = "配置文件不存在。";
            return false;
        }
        json root;
        input >> root;

        int schema = 1;
        readIfPresent(root, "schema", schema);
        readIfPresent(root, "game_directory", gameDirectory);
        readIfPresent(root, "auto_attach", autoAttach);
        readIfPresent(root, "confirmation", confirmation);
        readIfPresent(root, "god_mode", godMode);
        readIfPresent(root, "lock_health", lockHealth);
        readIfPresent(root, "lock_mana", lockMana);
        readIfPresent(root, "infinite_stamina", infiniteStamina);
        readIfPresent(root, "infinite_ammo", infiniteAmmo);
        readIfPresent(root, "peaceful", peaceful);
        readIfPresent(root, "kill_aura", killAura);
        readIfPresent(root, "freeze_time", freezeTime);
        readIfPresent(root, "sync_equipment_region", syncEquipmentRegion);
        readIfPresent(root, "sync_special_item_region", syncSpecialItemRegion);
        readIfPresent(root, "equip_anything_patch", equipAnythingPatch);
        readIfPresent(root, "region_spawn_patch", regionSpawnPatch);
        readIfPresent(root, "no_r_skill_cooldown_patch", noRSkillCooldownPatch);
        readIfPresent(root, "free_crafting_patch", freeCraftingPatch);
        readIfPresent(root, "health_value", healthValue);
        readIfPresent(root, "mana_value", manaValue);
        readIfPresent(root, "stamina_value", staminaValue);
        readIfPresent(root, "time_of_day", timeOfDay);
        readIfPresent(root, "time_scale", timeScale);
        readIfPresent(root, "aura_radius_blocks", auraRadiusBlocks);
        readIfPresent(root, "teleport_step_blocks", teleportStepBlocks);
        readIfPresent(root, "saved_x", savedX);
        readIfPresent(root, "saved_y", savedY);
        readIfPresent(root, "saved_z", savedZ);

        if (const auto hotkeysJson = root.find("hotkeys");
            hotkeysJson != root.end() && hotkeysJson->is_object()) {
            readIfPresent(*hotkeysJson, "attach", hotkeys.attach);
            readIfPresent(*hotkeysJson, "god_mode", hotkeys.godMode);
            readIfPresent(*hotkeysJson, "infinite_stamina", hotkeys.infiniteStamina);
            readIfPresent(
                *hotkeysJson,
                "no_r_skill_cooldown",
                hotkeys.noRSkillCooldown);
            readIfPresent(*hotkeysJson, "free_crafting", hotkeys.freeCrafting);
            readIfPresent(*hotkeysJson, "freeze_time", hotkeys.freezeTime);
            readIfPresent(*hotkeysJson, "peaceful", hotkeys.peaceful);
            readIfPresent(*hotkeysJson, "kill_aura", hotkeys.killAura);
            readIfPresent(*hotkeysJson, "teleport_saved", hotkeys.teleportSaved);
        }
        if (schema < 2) {
            // Version 1 assigned F1~F7 by default. Remove only those legacy
            // defaults while preserving any genuinely customized key.
            if (hotkeys.attach == 0x70) hotkeys.attach = 0;
            if (hotkeys.godMode == 0x71) hotkeys.godMode = 0;
            if (hotkeys.infiniteStamina == 0x72) hotkeys.infiniteStamina = 0;
            if (hotkeys.freezeTime == 0x73) hotkeys.freezeTime = 0;
            if (hotkeys.peaceful == 0x74) hotkeys.peaceful = 0;
            if (hotkeys.killAura == 0x75) hotkeys.killAura = 0;
            if (hotkeys.teleportSaved == 0x76) hotkeys.teleportSaved = 0;
        }
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

bool TrainerConfig::save(const std::filesystem::path& file, std::string& error) const {
    try {
        std::error_code directoryError;
        std::filesystem::create_directories(file.parent_path(), directoryError);
        json root{
            {"schema", 4},
            {"game_directory", gameDirectory},
            {"auto_attach", autoAttach},
            {"confirmation", confirmation},
            {"god_mode", godMode},
            {"lock_health", lockHealth},
            {"lock_mana", lockMana},
            {"infinite_stamina", infiniteStamina},
            {"infinite_ammo", infiniteAmmo},
            {"peaceful", peaceful},
            {"kill_aura", killAura},
            {"freeze_time", freezeTime},
            {"sync_equipment_region", syncEquipmentRegion},
            {"sync_special_item_region", syncSpecialItemRegion},
            {"equip_anything_patch", equipAnythingPatch},
            {"region_spawn_patch", regionSpawnPatch},
            {"no_r_skill_cooldown_patch", noRSkillCooldownPatch},
            {"free_crafting_patch", freeCraftingPatch},
            {"health_value", healthValue},
            {"mana_value", manaValue},
            {"stamina_value", staminaValue},
            {"time_of_day", timeOfDay},
            {"time_scale", timeScale},
            {"aura_radius_blocks", auraRadiusBlocks},
            {"teleport_step_blocks", teleportStepBlocks},
            {"saved_x", savedX},
            {"saved_y", savedY},
            {"saved_z", savedZ},
            {"hotkeys", {
                {"attach", hotkeys.attach},
                {"god_mode", hotkeys.godMode},
                {"infinite_stamina", hotkeys.infiniteStamina},
                {"no_r_skill_cooldown", hotkeys.noRSkillCooldown},
                {"free_crafting", hotkeys.freeCrafting},
                {"freeze_time", hotkeys.freezeTime},
                {"peaceful", hotkeys.peaceful},
                {"kill_aura", hotkeys.killAura},
                {"teleport_saved", hotkeys.teleportSaved}
            }}
        };

        std::ofstream output(file, std::ios::binary | std::ios::trunc);
        if (!output) {
            error = "无法创建配置文件。";
            return false;
        }
        output << root.dump(2);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

} // namespace cw
