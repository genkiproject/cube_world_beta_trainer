#pragma once

#include "Logger.h"
#include "TrainerEngine.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace cw {

class AppUI {
public:
    explicit AppUI(Logger& logger) : logger_(logger) {}
    void render(TrainerEngine& engine);

private:
    enum class Page {
        Dashboard,
        Character,
        Appearance,
        Items,
        Equipment,
        World,
        Features,
        Settings,
        Logs
    };

    enum class PendingAction {
        None,
        OverwriteInventory,
        AppendInventory,
        WriteEquipment,
        Teleport,
        TeleportSpecial
    };

    void renderSidebar(TrainerEngine& engine);
    void renderHeader(TrainerEngine& engine);
    void renderDashboard(TrainerEngine& engine);
    void renderCharacter(TrainerEngine& engine);
    void renderAppearance(TrainerEngine& engine);
    void renderItems(TrainerEngine& engine);
    void renderEquipment(TrainerEngine& engine);
    void renderWorld(TrainerEngine& engine);
    void renderFeatures(TrainerEngine& engine);
    void renderSettings(TrainerEngine& engine);
    void renderLogs();
    void renderConfirmation(TrainerEngine& engine);
    void executePending(TrainerEngine& engine);

    void loadEditorFromSnapshot(const PlayerSnapshot& snapshot);
    bool loadAppearanceEditor(TrainerEngine& engine, bool resetBaseline);
    void beginHotkeyCapture(TrainerEngine& engine, int& key, const char* label);
    void cancelHotkeyCapture(TrainerEngine& engine);
    void updateHotkeyCapture(TrainerEngine& engine);
    void hotkeyBindingRow(TrainerEngine& engine, const char* label, int& key);
    void openPending(TrainerEngine& engine, PendingAction action, const char* description);
    [[nodiscard]] std::optional<layout::ItemRaw> selectedRawItem(
        const TrainerEngine& engine) const;
    [[nodiscard]] std::string itemDisplayName(
        const TrainerEngine& engine,
        const layout::ItemRaw& item) const;
    static void sectionTitle(const char* title, const char* subtitle = nullptr);
    static void valueCard(const char* label, const std::string& value, std::uint32_t color);
    static std::string timeText(float milliseconds);
    static std::string virtualKeyName(int virtualKey);

    Logger& logger_;
    Page page_{Page::Dashboard};
    PendingAction pending_{PendingAction::None};
    std::string pendingDescription_;
    std::string lastActionMessage_;
    bool lastActionSucceeded_{};
    std::string identityActionMessage_;
    bool identityActionSucceeded_{};
    bool requestConfirmationPopup_{};
    bool initialized_{};
    bool editorInitialized_{};
    bool appearanceEditorInitialized_{};
    bool appearanceSourcesLoaded_{};
    bool copyDecorationTransform_{true};
    bool liveAppearancePreview_{true};
    bool hotkeyCaptureCompletedThisFrame_{};
    std::array<char, 256> search_{};
    std::array<char, 512> gameDirectory_{};
    std::array<bool, 256> hotkeyCaptureState_{};
    ItemGroup itemGroup_{ItemGroup::All};
    std::optional<std::size_t> selectedItem_;
    std::optional<std::size_t> selectedInventory_;
    std::optional<std::size_t> selectedSpecialLocation_;
    std::size_t selectedEquipment_{};
    int itemQuantity_{1};
    // User-facing star count. Cube World stores rarity as stars - 1.
    int itemRarity_{5};
    int itemMaterial_{-1};
    int itemModifier_{1};
    int targetInventoryTab_{};
    float editHealth_{};
    float editMana_{};
    float editStamina_{};
    int editLevel_{};
    int editExperience_{};
    int editGold_{};
    int editClass_{1};
    int editSpecialization_{};
    int editRace_{2};
    int selectedDecorationSlot_{};
    int selectedSourceSlot_{};
    std::size_t selectedAppearanceSource_{};
    std::uint64_t appearancePlayer_{};
    layout::AppearanceRaw appearanceEditor_{};
    layout::AppearanceRaw appearanceBaseline_{};
    int* hotkeyCaptureTarget_{};
    std::string hotkeyCaptureLabel_;
    double teleportX_{};
    double teleportY_{};
    double teleportZ_{};
};

} // namespace cw
