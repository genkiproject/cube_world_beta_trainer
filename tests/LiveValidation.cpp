#include "TrainerEngine.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string_view>

int wmain(int argc, wchar_t** argv) {
    if (argc < 3 || std::wstring_view(argv[2]) != L"--write-live-test") {
        std::cerr
            << "refusing_live_write: pass <runtime-directory> "
               "--write-live-test after backing up the save\n";
        return 64;
    }
    const std::filesystem::path runtimeDirectory =
        argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::current_path();

    cw::Logger logger;
    logger.initialize(runtimeDirectory / "logs");
    cw::TrainerEngine engine(logger, runtimeDirectory);
    engine.initialize();
    if (!engine.attached() && !engine.attach()) {
        std::cerr << "attach_failed: " << engine.lastError() << '\n';
        return 2;
    }
    if (!engine.player().valid || !engine.refreshInventory() ||
        !engine.refreshEquipment()) {
        std::cerr << "player_or_inventory_unavailable: " << engine.lastError() << '\n';
        return 3;
    }

    if (!engine.applyNoRSkillCooldown(true) ||
        !engine.patches().enabled("no_r_skill_cooldown") ||
        !engine.applyNoRSkillCooldown(false) ||
        engine.patches().enabled("no_r_skill_cooldown")) {
        std::cerr << "r_skill_cooldown_patch_roundtrip_failed\n";
        return 16;
    }
    if (!engine.applyFreeCrafting(true) ||
        !engine.patches().enabled("craft_without_material_check") ||
        !engine.patches().enabled("craft_without_material_consumption") ||
        !engine.applyFreeCrafting(false) ||
        engine.patches().enabled("craft_without_material_check") ||
        engine.patches().enabled("craft_without_material_consumption")) {
        std::cerr << "free_crafting_patch_roundtrip_failed\n";
        return 17;
    }

    const auto originalClass = engine.player().classType;
    const auto originalSpecialization = engine.player().specialization;
    const auto originalRace = engine.player().race;
    cw::layout::AppearanceRaw originalAppearance{};
    if (originalClass < 1 || originalClass > 4 ||
        originalSpecialization < 0 || originalSpecialization > 1 ||
        originalRace > 255 ||
        !engine.readPlayerAppearance(originalAppearance)) {
        std::cerr << "identity_or_appearance_read_failed\n";
        return 9;
    }
    const auto restoreIdentityAndAppearance = [&] {
        const bool classRestored =
            engine.setPlayerClass(originalClass, originalSpecialization);
        const bool raceRestored = engine.setPlayerRace(originalRace);
        const bool appearanceRestored =
            engine.writePlayerAppearance(originalAppearance);
        return classRestored && raceRestored && appearanceRestored;
    };

    const auto validationClass =
        static_cast<std::uint8_t>(originalClass % 4 + 1);
    const auto validationSpecialization =
        static_cast<std::int8_t>(1 - originalSpecialization);
    if (!engine.setPlayerClass(validationClass, validationSpecialization) ||
        engine.player().classType != validationClass ||
        engine.player().specialization != validationSpecialization) {
        restoreIdentityAndAppearance();
        std::cerr << "class_roundtrip_failed\n";
        return 10;
    }

    const std::uint32_t validationRace = originalRace == 2 ? 3 : 2;
    cw::layout::AppearanceRaw generatedRaceAppearance{};
    if (!engine.setPlayerRace(validationRace) ||
        engine.player().race != validationRace ||
        !engine.readPlayerAppearance(generatedRaceAppearance) ||
        std::memcmp(
            &originalAppearance,
            &generatedRaceAppearance,
            sizeof(originalAppearance)) == 0) {
        restoreIdentityAndAppearance();
        std::cerr << "race_or_appearance_rebuild_failed\n";
        return 11;
    }

    auto validationAppearance = originalAppearance;
    validationAppearance.wingsPosition.x += 0.125f;
    cw::layout::AppearanceRaw appearanceReadback{};
    if (!engine.writePlayerAppearance(validationAppearance) ||
        !engine.readPlayerAppearance(appearanceReadback) ||
        appearanceReadback.wingsPosition.x !=
            validationAppearance.wingsPosition.x ||
        !engine.refreshAppearanceSources()) {
        restoreIdentityAndAppearance();
        std::cerr << "appearance_roundtrip_failed\n";
        return 12;
    }
    const auto appearanceSourceCount = engine.appearanceSources().size();
    if (!restoreIdentityAndAppearance()) {
        std::cerr << "identity_or_appearance_restore_failed\n";
        return 13;
    }

    const auto& records = engine.items().records();
    const auto found = std::find_if(
        records.begin(),
        records.end(),
        [](const cw::ItemRecord& record) {
            return record.spawnable && record.category == 3 && record.id == 5;
        });
    if (found == records.end()) {
        std::cerr << "beta_longsword_record_missing\n";
        return 4;
    }

    constexpr std::uint32_t kValidationModifier = 0xC0DEF00D;
    const auto longsword = engine.items().makeItem(
        *found,
        engine.player().region,
        4, // Five stars are stored as rarity 4 in the 2019 Beta format.
        kValidationModifier,
        -1);

    const auto inventoryBefore = engine.inventory().size();
    if (!engine.appendInventoryItem(0, longsword, 1)) {
        std::cerr << "append_failed: " << engine.lastError() << '\n';
        return 5;
    }
    const auto generated = std::find_if(
        engine.inventory().begin(),
        engine.inventory().end(),
        [](const cw::InventorySlot& slot) {
            return slot.stack.item.category == 3 &&
                   slot.stack.item.id == 5 &&
                   slot.stack.item.rarity == 4 &&
                   slot.stack.item.modifier == kValidationModifier;
        });
    if (generated == engine.inventory().end()) {
        std::cerr << "append_writeback_not_found\n";
        return 6;
    }
    const auto generatedTab = generated->tab;
    const auto generatedSlot = generated->index;

    constexpr std::size_t kLeftWeaponSlot = 6;
    const auto originalEquipment = engine.equipment().at(kLeftWeaponSlot).item;
    if (!engine.writeEquipmentSlot(kLeftWeaponSlot, longsword)) {
        std::cerr << "equipment_write_failed: " << engine.lastError() << '\n';
        return 7;
    }
    const auto equipmentWritten =
        engine.equipment().at(kLeftWeaponSlot).item.category == 3 &&
        engine.equipment().at(kLeftWeaponSlot).item.id == 5 &&
        engine.equipment().at(kLeftWeaponSlot).item.rarity == 4 &&
        engine.equipment().at(kLeftWeaponSlot).item.modifier == kValidationModifier;
    const bool equipmentRestored =
        engine.writeEquipmentSlot(kLeftWeaponSlot, originalEquipment);
    if (!equipmentWritten || !equipmentRestored) {
        std::cerr << "equipment_readback_or_restore_failed\n";
        return 8;
    }

    bool specialRegionSyncTested = false;
    bool specialRegionSyncPassed = true;
    if (const auto special = std::find_if(
            engine.inventory().begin(),
            engine.inventory().end(),
            [](const cw::InventorySlot& slot) {
                return slot.stack.item.category == 24;
            });
        special != engine.inventory().end()) {
        specialRegionSyncTested = true;
        const auto visibleIndex = static_cast<std::size_t>(
            std::distance(engine.inventory().begin(), special));
        const auto originalStack = special->stack;
        auto wrongRegionItem = originalStack.item;
        wrongRegionItem.region.x += 12345;
        wrongRegionItem.region.y -= 12345;
        const bool originalSyncSetting = engine.config().syncSpecialItemRegion;
        specialRegionSyncPassed =
            engine.writeInventorySlot(
                visibleIndex,
                wrongRegionItem,
                originalStack.quantity);
        engine.config().syncSpecialItemRegion = true;
        engine.update(0.60f);
        specialRegionSyncPassed =
            specialRegionSyncPassed &&
            engine.refreshInventory() &&
            visibleIndex < engine.inventory().size() &&
            engine.inventory()[visibleIndex].stack.item.region.x ==
                engine.player().region.x &&
            engine.inventory()[visibleIndex].stack.item.region.y ==
                engine.player().region.y;
        const bool specialRestored = engine.writeInventorySlot(
            visibleIndex,
            originalStack.item,
            originalStack.quantity);
        engine.config().syncSpecialItemRegion = originalSyncSetting;
        if (!specialRegionSyncPassed || !specialRestored) {
            std::cerr << "special_region_sync_or_restore_failed\n";
            return 14;
        }
    }

    const bool specialScanSucceeded = engine.refreshSpecialLocations();
    const auto specialLocationCount = engine.specialLocations().size();
    const bool specialTypesValid =
        !specialScanSucceeded ||
        std::all_of(
            engine.specialLocations().begin(),
            engine.specialLocations().end(),
            [](const cw::SpecialLocation& location) {
                return location.markerType >= 6 &&
                       location.markerType <= 13 &&
                       !location.name.empty();
            });
    if (!specialTypesValid) {
        std::cerr << "special_location_type_mapping_failed\n";
        return 18;
    }
    bool specialTeleportPassed = false;
    if (specialScanSucceeded && !engine.specialLocations().empty()) {
        const auto originalX = engine.player().blockX;
        const auto originalY = engine.player().blockY;
        const auto originalZ = engine.player().blockZ;
        const auto location = engine.specialLocations().front();
        const bool teleported = engine.teleportToSpecialLocation(0);
        const bool arrived =
            teleported &&
            engine.player().blockX == static_cast<double>(location.blockX) + 2.0 &&
            engine.player().blockY == static_cast<double>(location.blockY) + 2.0 &&
            engine.player().blockZ == static_cast<double>(location.blockZ) + 4.0;
        const bool positionRestored =
            engine.teleportBlocks(originalX, originalY, originalZ);
        specialTeleportPassed = arrived && positionRestored;
        if (!specialTeleportPassed) {
            std::cerr << "special_teleport_or_position_restore_failed\n";
            return 15;
        }
    }

    std::cout
        << "ok"
        << " inventory_before=" << inventoryBefore
        << " inventory_after=" << engine.inventory().size()
        << " generated_tab=" << generatedTab
        << " generated_slot=" << generatedSlot
        << " category=3"
        << " id=5"
        << " rarity=4"
        << " material=" << static_cast<int>(longsword.material)
        << " identity_roundtrip=1"
        << " race_appearance_rebuilt=1"
        << " appearance_roundtrip=1"
        << " appearance_sources=" << appearanceSourceCount
        << " r_skill_cooldown_patch_roundtrip=1"
        << " free_crafting_patch_roundtrip=1"
        << " special_scan=" << (specialScanSucceeded ? 1 : 0)
        << " special_type_mapping=" << (specialTypesValid ? 1 : 0)
        << " special_locations=" << specialLocationCount
        << " special_teleport=" << (specialTeleportPassed ? 1 : 0)
        << " special_region_sync="
        << (specialRegionSyncTested && specialRegionSyncPassed ? 1 : 0)
        << " equipment_roundtrip=1\n";
    engine.detach();
    return 0;
}
