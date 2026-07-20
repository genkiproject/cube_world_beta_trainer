#include "TrainerEngine.h"

#include <algorithm>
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
    if (!engine.setPlayerRace(validationRace) ||
        engine.player().race != validationRace) {
        restoreIdentityAndAppearance();
        std::cerr << "race_roundtrip_failed\n";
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

    std::cout
        << "ok"
        << " inventory_before=" << inventoryBefore
        << " inventory_after=" << engine.inventory().size()
        << " generated_tab=" << generated->tab
        << " generated_slot=" << generated->index
        << " category=" << static_cast<int>(generated->stack.item.category)
        << " id=" << generated->stack.item.id
        << " rarity=" << static_cast<int>(generated->stack.item.rarity)
        << " material=" << static_cast<int>(generated->stack.item.material)
        << " identity_roundtrip=1"
        << " appearance_roundtrip=1"
        << " appearance_sources=" << appearanceSourceCount
        << " equipment_roundtrip=1\n";
    engine.detach();
    return 0;
}
