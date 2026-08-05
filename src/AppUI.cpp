#include "AppUI.h"

#include <Windows.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>

namespace cw {
namespace {

constexpr ImVec4 kAccent{0.22f, 0.62f, 0.96f, 1.0f};
constexpr ImVec4 kGood{0.20f, 0.78f, 0.48f, 1.0f};
constexpr ImVec4 kWarn{0.98f, 0.68f, 0.22f, 1.0f};
constexpr ImVec4 kBad{0.94f, 0.30f, 0.34f, 1.0f};
constexpr ImVec4 kMuted{0.58f, 0.63f, 0.71f, 1.0f};

std::string formatFloat(double value, int precision = 2) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(precision) << value;
    return stream.str();
}

const std::array<ItemGroup, 11> kGroups{
    ItemGroup::All, ItemGroup::Consumable, ItemGroup::Weapon, ItemGroup::Armor,
    ItemGroup::Material, ItemGroup::Pet, ItemGroup::Quest, ItemGroup::Artifact,
    ItemGroup::Special, ItemGroup::Other, ItemGroup::EntityName
};

struct RaceOption {
    std::uint32_t id;
    const char* name;
};

constexpr std::array<RaceOption, 16> kStandardRaces{{
    {0, "精灵（男）"},
    {1, "精灵（女）"},
    {2, "人类（男）"},
    {3, "人类（女）"},
    {4, "哥布林（男）"},
    {5, "哥布林（女）"},
    {7, "蜥蜴人（男）"},
    {8, "蜥蜴人（女）"},
    {9, "矮人（男）"},
    {10, "矮人（女）"},
    {11, "兽人（男）"},
    {12, "兽人（女）"},
    {13, "蛙人（男）"},
    {14, "蛙人（女）"},
    {15, "亡灵（男）"},
    {16, "亡灵（女）"}
}};

constexpr std::array<const char*, 4> kClassNames{
    "战士", "游侠", "法师", "盗贼"
};

constexpr std::array<const char*, 8> kDecorationSlotNames{
    "头部/脸", "头发", "手部", "脚部", "胸部", "尾巴", "肩部", "翅膀"
};

const char* raceName(std::uint32_t race) {
    for (const auto& option : kStandardRaces) {
        if (option.id == race) {
            return option.name;
        }
    }
    return "高级/实体种族";
}

const char* className(std::uint8_t classType) {
    return classType >= 1 && classType <= kClassNames.size()
               ? kClassNames[classType - 1]
               : "未知职业";
}

const char* specializationName(int classType, int specialization) {
    static constexpr const char* names[4][2]{
        {"狂战士", "守护者"},
        {"狙击手", "侦察兵"},
        {"火焰法师", "水系法师"},
        {"刺客", "忍者"}
    };
    if (classType < 1 || classType > 4 ||
        specialization < 0 || specialization > 1) {
        return "未知专精";
    }
    return names[classType - 1][specialization];
}

std::int16_t& decorationModel(layout::AppearanceRaw& appearance, int slot) {
    switch (slot) {
    case 0: return appearance.headModel;
    case 1: return appearance.hairModel;
    case 2: return appearance.handsModel;
    case 3: return appearance.feetModel;
    case 4: return appearance.chestModel;
    case 5: return appearance.tailModel;
    case 6: return appearance.shoulderModel;
    default: return appearance.wingsModel;
    }
}

const std::int16_t& decorationModel(
    const layout::AppearanceRaw& appearance,
    int slot) {
    switch (slot) {
    case 0: return appearance.headModel;
    case 1: return appearance.hairModel;
    case 2: return appearance.handsModel;
    case 3: return appearance.feetModel;
    case 4: return appearance.chestModel;
    case 5: return appearance.tailModel;
    case 6: return appearance.shoulderModel;
    default: return appearance.wingsModel;
    }
}

float& decorationScale(layout::AppearanceRaw& appearance, int slot) {
    switch (slot) {
    case 0: return appearance.headScale;
    case 1: return appearance.headScale;
    case 2: return appearance.handsScale;
    case 3: return appearance.feetScale;
    case 4: return appearance.chestScale;
    case 5: return appearance.tailScale;
    case 6: return appearance.shoulderScale;
    default: return appearance.wingsScale;
    }
}

const float& decorationScale(const layout::AppearanceRaw& appearance, int slot) {
    switch (slot) {
    case 0: return appearance.headScale;
    case 1: return appearance.headScale;
    case 2: return appearance.handsScale;
    case 3: return appearance.feetScale;
    case 4: return appearance.chestScale;
    case 5: return appearance.tailScale;
    case 6: return appearance.shoulderScale;
    default: return appearance.wingsScale;
    }
}

layout::Vec3f& decorationPosition(layout::AppearanceRaw& appearance, int slot) {
    switch (slot) {
    case 0: return appearance.headPosition;
    case 1: return appearance.headPosition;
    case 2: return appearance.handsPosition;
    case 3: return appearance.feetPosition;
    case 4: return appearance.chestPosition;
    case 5: return appearance.unknownPosition;
    case 6: return appearance.unknownPosition;
    default: return appearance.wingsPosition;
    }
}

const layout::Vec3f& decorationPosition(
    const layout::AppearanceRaw& appearance,
    int slot) {
    switch (slot) {
    case 0: return appearance.headPosition;
    case 1: return appearance.headPosition;
    case 2: return appearance.handsPosition;
    case 3: return appearance.feetPosition;
    case 4: return appearance.chestPosition;
    case 5: return appearance.unknownPosition;
    case 6: return appearance.unknownPosition;
    default: return appearance.wingsPosition;
    }
}

bool checkboxWithHelp(const char* label, bool* value, const char* help) {
    const bool changed = ImGui::Checkbox(label, value);
    if (help && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", help);
    }
    return changed;
}

} // namespace

void AppUI::sectionTitle(const char* title, const char* subtitle) {
    ImGui::TextUnformatted(title);
    if (subtitle) {
        ImGui::TextColored(kMuted, "%s", subtitle);
    }
    ImGui::Spacing();
}

void AppUI::valueCard(
    const char* label,
    const std::string& value,
    std::uint32_t color) {
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const float width = std::max(150.0f, (available.x - 36.0f) / 4.0f);
    ImGui::BeginChild(label, ImVec2(width, 82.0f), true, ImGuiWindowFlags_NoScrollbar);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(color), "%s", label);
    ImGui::SetWindowFontScale(1.28f);
    ImGui::TextUnformatted(value.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
}

std::string AppUI::timeText(float milliseconds) {
    const int totalSeconds = static_cast<int>(milliseconds / 1000.0f) % 86400;
    const int hour = (totalSeconds / 3600 + 24) % 24;
    const int minute = (totalSeconds / 60) % 60;
    char buffer[32]{};
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", hour, minute);
    return buffer;
}

std::string AppUI::virtualKeyName(int virtualKey) {
    if (virtualKey == 0) {
        return "未绑定";
    }
    if (virtualKey >= '0' && virtualKey <= '9') {
        return std::string(1, static_cast<char>(virtualKey));
    }
    if (virtualKey >= 'A' && virtualKey <= 'Z') {
        return std::string(1, static_cast<char>(virtualKey));
    }
    if (virtualKey >= VK_F1 && virtualKey <= VK_F24) {
        return "F" + std::to_string(virtualKey - VK_F1 + 1);
    }
    if (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_NUMPAD9) {
        return "小键盘 " + std::to_string(virtualKey - VK_NUMPAD0);
    }
    switch (virtualKey) {
    case VK_BACK: return "Backspace";
    case VK_TAB: return "Tab";
    case VK_RETURN: return "Enter";
    case VK_SHIFT: return "Shift";
    case VK_CONTROL: return "Ctrl";
    case VK_MENU: return "Alt";
    case VK_PAUSE: return "Pause";
    case VK_CAPITAL: return "Caps Lock";
    case VK_ESCAPE: return "Esc";
    case VK_SPACE: return "空格";
    case VK_PRIOR: return "Page Up";
    case VK_NEXT: return "Page Down";
    case VK_INSERT: return "Insert";
    case VK_DELETE: return "Delete";
    case VK_HOME: return "Home";
    case VK_END: return "End";
    case VK_LEFT: return "方向左";
    case VK_UP: return "方向上";
    case VK_RIGHT: return "方向右";
    case VK_DOWN: return "方向下";
    case VK_SNAPSHOT: return "Print Screen";
    case VK_SCROLL: return "Scroll Lock";
    case VK_NUMLOCK: return "Num Lock";
    case VK_MULTIPLY: return "小键盘 *";
    case VK_ADD: return "小键盘 +";
    case VK_SUBTRACT: return "小键盘 -";
    case VK_DECIMAL: return "小键盘 .";
    case VK_DIVIDE: return "小键盘 /";
    case VK_LSHIFT: return "左 Shift";
    case VK_RSHIFT: return "右 Shift";
    case VK_LCONTROL: return "左 Ctrl";
    case VK_RCONTROL: return "右 Ctrl";
    case VK_LMENU: return "左 Alt";
    case VK_RMENU: return "右 Alt";
    default: {
        char buffer[16]{};
        std::snprintf(buffer, sizeof(buffer), "VK 0x%02X", virtualKey);
        return buffer;
    }
    }
}

void AppUI::beginHotkeyCapture(
    TrainerEngine& engine,
    int& key,
    const char* label) {
    hotkeyCaptureTarget_ = &key;
    hotkeyCaptureLabel_ = label;
    for (int virtualKey = 0; virtualKey <= 0xFF; ++virtualKey) {
        hotkeyCaptureState_[static_cast<std::size_t>(virtualKey)] =
            (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
    }
    engine.setHotkeyCaptureActive(true);
}

void AppUI::cancelHotkeyCapture(TrainerEngine& engine) {
    hotkeyCaptureTarget_ = nullptr;
    hotkeyCaptureLabel_.clear();
    hotkeyCaptureState_.fill(false);
    engine.setHotkeyCaptureActive(false);
}

void AppUI::updateHotkeyCapture(TrainerEngine& engine) {
    if (!hotkeyCaptureTarget_) {
        return;
    }
    for (int virtualKey = 0x08; virtualKey <= 0xFE; ++virtualKey) {
        const bool down = (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
        const auto index = static_cast<std::size_t>(virtualKey);
        const bool pressed = down && !hotkeyCaptureState_[index];
        hotkeyCaptureState_[index] = down;
        if (!pressed) {
            continue;
        }
        if (virtualKey == VK_ESCAPE) {
            hotkeyCaptureCompletedThisFrame_ = true;
            cancelHotkeyCapture(engine);
            return;
        }
        *hotkeyCaptureTarget_ = virtualKey;
        hotkeyCaptureCompletedThisFrame_ = true;
        cancelHotkeyCapture(engine);
        return;
    }
}

void AppUI::hotkeyBindingRow(
    TrainerEngine& engine,
    const char* label,
    int& key) {
    ImGui::PushID(label);
    if (hotkeyCaptureCompletedThisFrame_) {
        ImGui::BeginDisabled();
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(185.0f);
    const bool capturing = hotkeyCaptureTarget_ == &key;
    const std::string buttonText =
        capturing ? "请按键盘按键…（Esc 取消）" : virtualKeyName(key);
    if (ImGui::Button(buttonText.c_str(), ImVec2(240.0f, 0.0f))) {
        beginHotkeyCapture(engine, key, label);
    }
    ImGui::SameLine();
    if (ImGui::Button("清除")) {
        if (capturing) {
            cancelHotkeyCapture(engine);
        }
        key = 0;
    }
    if (hotkeyCaptureCompletedThisFrame_) {
        ImGui::EndDisabled();
    }
    ImGui::PopID();
}

void AppUI::render(TrainerEngine& engine) {
    hotkeyCaptureCompletedThisFrame_ = false;
    updateHotkeyCapture(engine);
    if (!initialized_) {
        const auto& path = engine.config().gameDirectory;
        strncpy_s(gameDirectory_.data(), gameDirectory_.size(), path.c_str(), _TRUNCATE);
        initialized_ = true;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin(
        "Cube World Beta Trainer",
        nullptr,
        ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings);

    renderSidebar(engine);
    ImGui::SameLine();

    ImGui::BeginChild("##workspace", ImVec2(0, 0), false);
    renderHeader(engine);
    ImGui::Separator();
    ImGui::Spacing();

    switch (page_) {
    case Page::Dashboard: renderDashboard(engine); break;
    case Page::Character: renderCharacter(engine); break;
    case Page::Appearance: renderAppearance(engine); break;
    case Page::Items: renderItems(engine); break;
    case Page::Equipment: renderEquipment(engine); break;
    case Page::World: renderWorld(engine); break;
    case Page::Features: renderFeatures(engine); break;
    case Page::Settings: renderSettings(engine); break;
    case Page::Logs: renderLogs(); break;
    }
    renderConfirmation(engine);
    ImGui::EndChild();
    ImGui::End();
}

void AppUI::renderSidebar(TrainerEngine& engine) {
    ImGui::BeginChild("##sidebar", ImVec2(190.0f, 0), true);
    ImGui::SetWindowFontScale(1.18f);
    ImGui::TextColored(kAccent, "CUBE WORLD");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextColored(kMuted, "Beta 外部修改器");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    struct Entry {
        Page page;
        const char* label;
    };
    static constexpr Entry entries[] = {
        {Page::Dashboard, "总览"},
        {Page::Character, "角色状态"},
        {Page::Appearance, "职业与外观"},
        {Page::Items, "物品与背包"},
        {Page::Equipment, "装备编辑"},
        {Page::World, "世界与传送"},
        {Page::Features, "常用功能"},
        {Page::Settings, "设置与热键"},
        {Page::Logs, "运行日志"}
    };
    for (const auto& entry : entries) {
        if (ImGui::Selectable(entry.label, page_ == entry.page, 0, ImVec2(0, 36))) {
            page_ = entry.page;
        }
    }

    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowHeight() - 116.0f));
    ImGui::Separator();
    const bool online = engine.attached() && engine.pointers().signatureVerified;
    ImGui::TextColored(online ? kGood : kBad, online ? "● 已安全附加" : "● 未附加");
    if (engine.attached()) {
        ImGui::TextColored(kMuted, "PID %lu", engine.memory().processId());
    } else {
        ImGui::TextColored(kMuted, "可手动附加或设置热键");
    }
    ImGui::EndChild();
}

void AppUI::renderHeader(TrainerEngine& engine) {
    const bool ready = engine.attached() && engine.pointers().signatureVerified;
    ImGui::SetWindowFontScale(1.15f);
    ImGui::TextUnformatted("Cube World Beta Trainer");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SameLine();
    ImGui::TextColored(ready ? kGood : kWarn, ready ? "  已验证 2019 x64 版本" : "  等待游戏进程");

    const float buttonsWidth = ready ? 305.0f : 390.0f;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 20.0f, ImGui::GetWindowWidth() - buttonsWidth));
    if (!engine.attached()) {
        if (ImGui::Button("启动游戏")) {
            engine.launchGame();
        }
        ImGui::SameLine();
        if (ImGui::Button("附加进程")) {
            engine.attach();
        }
    } else {
        if (ImGui::Button("重新扫描")) {
            engine.rescan();
        }
        ImGui::SameLine();
        if (ImGui::Button("分离")) {
            engine.detach();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("保存配置")) {
        engine.saveConfig();
    }
}

void AppUI::renderDashboard(TrainerEngine& engine) {
    sectionTitle("运行总览", "实时读取游戏状态；写入功能仅在版本签名验证通过后开放。");
    const auto& player = engine.player();
    if (!player.valid) {
        ImGui::TextColored(kWarn, "游戏尚未进入可操作的世界/角色。请进入存档后等待自动刷新。");
        if (!engine.lastError().empty()) {
            ImGui::Spacing();
            ImGui::TextWrapped("最近错误：%s", engine.lastError().c_str());
        }
        return;
    }

    valueCard("生命", formatFloat(player.health, 1), IM_COL32(238, 77, 88, 255));
    ImGui::SameLine();
    valueCard("法力", formatFloat(player.mana, 2), IM_COL32(72, 145, 245, 255));
    ImGui::SameLine();
    valueCard("耐力", formatFloat(player.stamina, 2), IM_COL32(58, 199, 126, 255));
    ImGui::SameLine();
    valueCard("金币", std::to_string(player.gold), IM_COL32(242, 185, 56, 255));

    ImGui::Spacing();
    valueCard("等级", std::to_string(player.level), IM_COL32(170, 114, 244, 255));
    ImGui::SameLine();
    valueCard("经验", std::to_string(player.experience), IM_COL32(104, 182, 255, 255));
    ImGui::SameLine();
    valueCard("世界时间", timeText(player.worldTime), IM_COL32(250, 155, 75, 255));
    ImGui::SameLine();
    valueCard(
        "区域",
        std::to_string(player.region.x) + ", " + std::to_string(player.region.y),
        IM_COL32(125, 205, 170, 255));

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    sectionTitle("快捷开关");
    ImGui::Checkbox("无敌模式", &engine.config().godMode);
    ImGui::SameLine(230);
    ImGui::Checkbox("无限耐力", &engine.config().infiniteStamina);
    ImGui::SameLine(460);
    ImGui::Checkbox("固定时间", &engine.config().freezeTime);
    ImGui::Checkbox("怪物不攻击", &engine.config().peaceful);
    ImGui::SameLine(230);
    ImGui::Checkbox("杀戮光环", &engine.config().killAura);
    ImGui::SameLine(460);
    ImGui::Checkbox("无限弹药/消耗品", &engine.config().infiniteAmmo);

    ImGui::Spacing();
    ImGui::TextColored(
        kMuted,
        "坐标：X %s  Y %s  Z %s（方块）",
        formatFloat(player.blockX).c_str(),
        formatFloat(player.blockY).c_str(),
        formatFloat(player.blockZ).c_str());
}

void AppUI::loadEditorFromSnapshot(const PlayerSnapshot& snapshot) {
    editHealth_ = snapshot.health;
    editMana_ = snapshot.mana;
    editStamina_ = snapshot.stamina;
    editLevel_ = static_cast<int>(snapshot.level);
    editExperience_ = snapshot.experience;
    editGold_ = snapshot.gold;
    teleportX_ = snapshot.blockX;
    teleportY_ = snapshot.blockY;
    teleportZ_ = snapshot.blockZ;
    editorInitialized_ = true;
}

void AppUI::renderCharacter(TrainerEngine& engine) {
    sectionTitle("角色状态", "数值可立即设置，也可开启持续锁定。");
    const auto& snapshot = engine.player();
    if (!snapshot.valid) {
        ImGui::TextColored(kWarn, "请先附加进程并进入角色。");
        return;
    }
    if (!editorInitialized_) {
        loadEditorFromSnapshot(snapshot);
    }
    if (ImGui::Button("从游戏刷新编辑值")) {
        loadEditorFromSnapshot(snapshot);
    }
    ImGui::Spacing();

    ImGui::BeginChild("##character_left", ImVec2(420, 0), true);
    sectionTitle("生命与资源");
    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("生命值", &editHealth_, 1.0f, 100.0f, "%.2f");
    ImGui::SameLine();
    if (ImGui::Button("设置##hp")) {
        engine.setHealth(editHealth_);
    }
    ImGui::Checkbox("锁定生命", &engine.config().lockHealth);
    engine.config().healthValue = editHealth_;
    ImGui::SameLine();
    ImGui::Checkbox("无敌模式", &engine.config().godMode);

    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("法力值", &editMana_, 0.1f, 1.0f, "%.3f");
    ImGui::SameLine();
    if (ImGui::Button("设置##mana")) {
        engine.setMana(editMana_);
    }
    ImGui::Checkbox("锁定法力", &engine.config().lockMana);
    engine.config().manaValue = editMana_;

    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("耐力值", &editStamina_, 0.1f, 1.0f, "%.3f");
    ImGui::SameLine();
    if (ImGui::Button("设置##stamina")) {
        engine.setStamina(editStamina_);
    }
    ImGui::Checkbox("无限耐力", &engine.config().infiniteStamina);
    engine.config().staminaValue = editStamina_;
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##character_right", ImVec2(0, 0), true);
    sectionTitle("成长与货币");
    ImGui::SetNextItemWidth(200);
    ImGui::InputInt("等级", &editLevel_);
    ImGui::SameLine();
    if (ImGui::Button("设置##level")) {
        engine.setLevel(static_cast<std::uint32_t>(std::max(editLevel_, 1)));
    }
    ImGui::SetNextItemWidth(200);
    ImGui::InputInt("经验", &editExperience_);
    ImGui::SameLine();
    if (ImGui::Button("设置##xp")) {
        engine.setExperience(std::max(editExperience_, 0));
    }
    ImGui::SetNextItemWidth(200);
    ImGui::InputInt("金币", &editGold_);
    ImGui::SameLine();
    if (ImGui::Button("设置##gold")) {
        engine.setGold(std::max(editGold_, 0));
    }
    ImGui::Spacing();
    ImGui::TextColored(kWarn, "提示");
    ImGui::TextWrapped(
        "游戏本身可能在升级、换区或保存时重新计算部分数值。"
        "需要持续保持时请使用左侧锁定开关。修改等级/经验前建议备份 Save 目录。");
    ImGui::EndChild();
}

bool AppUI::loadAppearanceEditor(
    TrainerEngine& engine,
    bool resetBaseline) {
    layout::AppearanceRaw appearance{};
    if (!engine.readPlayerAppearance(appearance)) {
        return false;
    }
    appearanceEditor_ = appearance;
    if (resetBaseline) {
        appearanceBaseline_ = appearance;
        appearanceSourcesLoaded_ = false;
        selectedAppearanceSource_ = 0;
    }
    editClass_ = static_cast<int>(engine.player().classType);
    editSpecialization_ = static_cast<int>(engine.player().specialization);
    editRace_ = static_cast<int>(engine.player().race);
    appearancePlayer_ = engine.pointers().player;
    appearanceEditorInitialized_ = true;
    return true;
}

void AppUI::renderAppearance(TrainerEngine& engine) {
    sectionTitle(
        "职业、种族与模型装饰",
        "直接编辑 Beta/Steam 2019 Creature 数据；附近实体可作为外观部件来源。");
    if (!engine.player().valid) {
        appearanceEditorInitialized_ = false;
        ImGui::TextColored(kWarn, "请先附加进程并进入角色。");
        return;
    }
    if (!appearanceEditorInitialized_ ||
        appearancePlayer_ != engine.pointers().player) {
        if (!loadAppearanceEditor(engine, true)) {
            ImGui::TextColored(kBad, "读取玩家外观失败，请重新扫描后重试。");
            return;
        }
    }
    if (!appearanceSourcesLoaded_) {
        engine.refreshAppearanceSources();
        appearanceSourcesLoaded_ = true;
    }

    ImGui::BeginChild("##identity_editor", ImVec2(390.0f, 0.0f), true);
    sectionTitle("身份设置", "职业和种族写入后立即生效。");

    const char* classPreview =
        editClass_ >= 1 && editClass_ <= 4
            ? kClassNames[static_cast<std::size_t>(editClass_ - 1)]
            : "未知职业";
    ImGui::SetNextItemWidth(230.0f);
    if (ImGui::BeginCombo("职业", classPreview)) {
        for (int index = 0; index < static_cast<int>(kClassNames.size()); ++index) {
            const int classId = index + 1;
            if (ImGui::Selectable(
                    kClassNames[static_cast<std::size_t>(index)],
                    editClass_ == classId)) {
                editClass_ = classId;
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SetNextItemWidth(230.0f);
    if (ImGui::BeginCombo(
            "专精",
            specializationName(editClass_, editSpecialization_))) {
        for (int specialization = 0; specialization <= 1; ++specialization) {
            if (ImGui::Selectable(
                    specializationName(editClass_, specialization),
                    editSpecialization_ == specialization)) {
                editSpecialization_ = specialization;
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::Button("应用职业与专精", ImVec2(230.0f, 0.0f))) {
        engine.setPlayerClass(
            static_cast<std::uint8_t>(std::clamp(editClass_, 1, 4)),
            static_cast<std::int8_t>(std::clamp(editSpecialization_, 0, 1)));
    }
    ImGui::TextColored(
        kMuted,
        "当前：%s / %s（ID %u:%d）",
        className(engine.player().classType),
        specializationName(
            static_cast<int>(engine.player().classType),
            static_cast<int>(engine.player().specialization)),
        static_cast<unsigned>(engine.player().classType),
        static_cast<int>(engine.player().specialization));

    ImGui::Spacing();
    ImGui::SeparatorText("种族");
    std::string racePreview = raceName(static_cast<std::uint32_t>(
        std::clamp(editRace_, 0, 255)));
    racePreview += "（ID " + std::to_string(editRace_) + "）";
    ImGui::SetNextItemWidth(230.0f);
    if (ImGui::BeginCombo("标准种族", racePreview.c_str())) {
        for (const auto& option : kStandardRaces) {
            if (ImGui::Selectable(
                    option.name,
                    editRace_ == static_cast<int>(option.id))) {
                editRace_ = static_cast<int>(option.id);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(230.0f);
    if (ImGui::InputInt("高级种族 ID", &editRace_, 1, 10)) {
        editRace_ = std::clamp(editRace_, 0, 255);
    }
    if (ImGui::Button("应用种族", ImVec2(230.0f, 0.0f))) {
        const bool applied = engine.setPlayerRace(static_cast<std::uint32_t>(
            std::clamp(editRace_, 0, 255)));
        identityActionSucceeded_ = applied;
        if (applied) {
            loadAppearanceEditor(engine, false);
            identityActionMessage_ = "种族与对应的 Beta 外观模型已重建。";
        } else {
            identityActionMessage_ = "种族应用失败：" + engine.lastError();
        }
    }
    ImGui::TextColored(
        kMuted,
        "当前：%s（ID %u）",
        raceName(engine.player().race),
        static_cast<unsigned>(engine.player().race));
    ImGui::TextWrapped(
        "标准列表来自 Beta/Release 种族编号。高级 ID 主要供实体种族实验，"
        "部分编号没有玩家动画或素材，切换前建议保存并保留右侧外观基线。");
    if (!identityActionMessage_.empty()) {
        ImGui::TextColored(
            identityActionSucceeded_ ? kGood : kBad,
            "%s",
            identityActionMessage_.c_str());
    }

    ImGui::Spacing();
    ImGui::SeparatorText("外观保护");
    if (ImGui::Button("从玩家重新读取")) {
        loadAppearanceEditor(engine, false);
    }
    ImGui::SameLine();
    if (ImGui::Button("恢复进入页面时外观")) {
        appearanceEditor_ = appearanceBaseline_;
        engine.writePlayerAppearance(appearanceEditor_);
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##decoration_editor", ImVec2(0.0f, 0.0f), true);
    sectionTitle(
        "模型装饰拼接",
        "从附近已加载实体复制模型部件；编辑值只作用于玩家，不改来源实体。");

    if (ImGui::Button("刷新附近外观来源")) {
        engine.refreshAppearanceSources();
        appearanceSourcesLoaded_ = true;
        selectedAppearanceSource_ = 0;
    }
    ImGui::SameLine();
    ImGui::TextColored(
        kMuted,
        "已发现 %zu 个实体",
        engine.appearanceSources().size());

    const auto& sources = engine.appearanceSources();
    std::string sourcePreview = "没有可用来源";
    if (!sources.empty()) {
        selectedAppearanceSource_ =
            std::min(selectedAppearanceSource_, sources.size() - 1);
        const auto& source = sources[selectedAppearanceSource_];
        sourcePreview =
            source.name + " · " + raceName(source.race) +
            " · " + formatFloat(source.distanceBlocks, 1) + " 格";
    }
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##appearance_source", sourcePreview.c_str())) {
        for (std::size_t index = 0; index < sources.size(); ++index) {
            const auto& source = sources[index];
            const std::string label =
                source.name + " · " + raceName(source.race) +
                " [ID " + std::to_string(source.race) + "] · " +
                formatFloat(source.distanceBlocks, 1) + " 格##source" +
                std::to_string(index);
            if (ImGui::Selectable(
                    label.c_str(),
                    selectedAppearanceSource_ == index)) {
                selectedAppearanceSource_ = index;
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SetNextItemWidth(180.0f);
    if (ImGui::BeginCombo(
            "来源部件",
            kDecorationSlotNames[static_cast<std::size_t>(selectedSourceSlot_)])) {
        for (int slot = 0; slot < static_cast<int>(kDecorationSlotNames.size()); ++slot) {
            if (ImGui::Selectable(
                    kDecorationSlotNames[static_cast<std::size_t>(slot)],
                    selectedSourceSlot_ == slot)) {
                selectedSourceSlot_ = slot;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180.0f);
    if (ImGui::BeginCombo(
            "装到玩家槽位",
            kDecorationSlotNames[static_cast<std::size_t>(selectedDecorationSlot_)])) {
        for (int slot = 0; slot < static_cast<int>(kDecorationSlotNames.size()); ++slot) {
            if (ImGui::Selectable(
                    kDecorationSlotNames[static_cast<std::size_t>(slot)],
                    selectedDecorationSlot_ == slot)) {
                selectedDecorationSlot_ = slot;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox("同时复制来源缩放与位置", &copyDecorationTransform_);
    ImGui::SameLine();
    ImGui::Checkbox("实时预览", &liveAppearancePreview_);

    if (!sources.empty()) {
        const auto& source = sources[selectedAppearanceSource_];
        ImGui::TextColored(
            kMuted,
            "来源模型 ID：%d；缩放 %.3f；位置 %.3f, %.3f, %.3f",
            static_cast<int>(decorationModel(source.appearance, selectedSourceSlot_)),
            decorationScale(source.appearance, selectedSourceSlot_),
            decorationPosition(source.appearance, selectedSourceSlot_).x,
            decorationPosition(source.appearance, selectedSourceSlot_).y,
            decorationPosition(source.appearance, selectedSourceSlot_).z);
        if (ImGui::Button("把来源部件缝到玩家身上", ImVec2(260.0f, 0.0f))) {
            decorationModel(appearanceEditor_, selectedDecorationSlot_) =
                decorationModel(source.appearance, selectedSourceSlot_);
            if (copyDecorationTransform_) {
                decorationScale(appearanceEditor_, selectedDecorationSlot_) =
                    decorationScale(source.appearance, selectedSourceSlot_);
                decorationPosition(appearanceEditor_, selectedDecorationSlot_) =
                    decorationPosition(source.appearance, selectedSourceSlot_);
            }
            if (liveAppearancePreview_) {
                engine.writePlayerAppearance(appearanceEditor_);
            }
        }
    } else {
        ImGui::TextColored(
            kWarn,
            "附近没有可读取实体。靠近 NPC、宠物或怪物后点击刷新。");
    }

    ImGui::Spacing();
    ImGui::SeparatorText("选中玩家槽位精调");
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::BeginCombo(
            "编辑槽位",
            kDecorationSlotNames[static_cast<std::size_t>(selectedDecorationSlot_)])) {
        for (int slot = 0; slot < static_cast<int>(kDecorationSlotNames.size()); ++slot) {
            if (ImGui::Selectable(
                    kDecorationSlotNames[static_cast<std::size_t>(slot)],
                    selectedDecorationSlot_ == slot)) {
                selectedDecorationSlot_ = slot;
            }
        }
        ImGui::EndCombo();
    }

    bool appearanceChanged = false;
    int modelId = static_cast<int>(
        decorationModel(appearanceEditor_, selectedDecorationSlot_));
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::InputInt("模型 ID", &modelId, 1, 10)) {
        modelId = std::clamp(
            modelId,
            static_cast<int>(std::numeric_limits<std::int16_t>::min()),
            static_cast<int>(std::numeric_limits<std::int16_t>::max()));
        decorationModel(appearanceEditor_, selectedDecorationSlot_) =
            static_cast<std::int16_t>(modelId);
        appearanceChanged = true;
    }

    float& scale = decorationScale(
        appearanceEditor_,
        selectedDecorationSlot_);
    ImGui::SetNextItemWidth(360.0f);
    appearanceChanged |= ImGui::SliderFloat(
        "缩放滑块",
        &scale,
        0.05f,
        8.0f,
        "%.3f");
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::InputFloat("缩放精确值", &scale, 0.01f, 0.1f, "%.4f")) {
        scale = std::clamp(scale, 0.001f, 100.0f);
        appearanceChanged = true;
    }

    auto& position = decorationPosition(
        appearanceEditor_,
        selectedDecorationSlot_);
    float positionValues[3]{position.x, position.y, position.z};
    ImGui::SetNextItemWidth(420.0f);
    if (ImGui::SliderFloat3(
            "位置滑块 X/Y/Z",
            positionValues,
            -20.0f,
            20.0f,
            "%.3f")) {
        position = {positionValues[0], positionValues[1], positionValues[2]};
        appearanceChanged = true;
    }
    positionValues[0] = position.x;
    positionValues[1] = position.y;
    positionValues[2] = position.z;
    ImGui::SetNextItemWidth(420.0f);
    if (ImGui::InputFloat3(
            "位置精确值 X/Y/Z",
            positionValues,
            "%.4f")) {
        for (float& value : positionValues) {
            value = std::clamp(value, -1000.0f, 1000.0f);
        }
        position = {positionValues[0], positionValues[1], positionValues[2]};
        appearanceChanged = true;
    }

    if (selectedDecorationSlot_ == 5 || selectedDecorationSlot_ == 6) {
        ImGui::TextColored(
            kWarn,
            "Beta 结构中尾巴与肩部共用一组未命名挂点位置；调整一个会影响另一个。");
    }

    if (appearanceChanged && liveAppearancePreview_) {
        engine.writePlayerAppearance(appearanceEditor_);
    }
    if (ImGui::Button("应用全部外观", ImVec2(160.0f, 0.0f))) {
        engine.writePlayerAppearance(appearanceEditor_);
    }
    ImGui::SameLine();
    if (ImGui::Button("恢复此槽基线", ImVec2(150.0f, 0.0f))) {
        decorationModel(appearanceEditor_, selectedDecorationSlot_) =
            decorationModel(appearanceBaseline_, selectedDecorationSlot_);
        decorationScale(appearanceEditor_, selectedDecorationSlot_) =
            decorationScale(appearanceBaseline_, selectedDecorationSlot_);
        decorationPosition(appearanceEditor_, selectedDecorationSlot_) =
            decorationPosition(appearanceBaseline_, selectedDecorationSlot_);
        if (liveAppearancePreview_) {
            engine.writePlayerAppearance(appearanceEditor_);
        }
    }
    ImGui::EndChild();
}

std::string AppUI::itemDisplayName(
    const TrainerEngine& engine,
    const layout::ItemRaw& item) const {
    for (const auto& record : engine.items().records()) {
        if (record.spawnable &&
            record.category == item.category &&
            record.id == item.id) {
            return record.nameZh;
        }
    }
    return "类型 " + std::to_string(item.category) + " / 子类型 " + std::to_string(item.id);
}

std::optional<layout::ItemRaw> AppUI::selectedRawItem(
    const TrainerEngine& engine) const {
    if (!selectedItem_ || *selectedItem_ >= engine.items().records().size()) {
        return std::nullopt;
    }
    const auto& record = engine.items().records()[*selectedItem_];
    if (!record.spawnable || !engine.player().valid) {
        return std::nullopt;
    }
    return engine.items().makeItem(
        record,
        engine.player().region,
        itemRarity_ - 1,
        static_cast<std::uint32_t>(std::max(itemModifier_, 0)),
        itemMaterial_);
}

void AppUI::renderItems(TrainerEngine& engine) {
    sectionTitle("物品数据库与背包", "特殊物品优先定位真实地标获取；普通物品可写入现有槽位或安全追加。");

    if (ImGui::CollapsingHeader(
            "当前区域特殊物品定位",
            ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::TextWrapped(
            "直接读取 Beta 世界生成的原始地标记录，不依赖玩家是否询问过 NPC；"
            "再使用游戏自己的区域解析器精确过滤当前 land。若地图瓦片尚未生成，"
            "请打开地图并在玩家附近停留片刻。");
        if (ImGui::Button("扫描当前区域", ImVec2(170.0f, 34.0f))) {
            const bool scanned = engine.refreshSpecialLocations();
            selectedSpecialLocation_.reset();
            lastActionSucceeded_ = scanned;
            lastActionMessage_ = scanned
                ? "已绕过 NPC 揭示状态，按 Beta 特殊图标类型精确匹配当前区域。"
                : "扫描失败：" + engine.lastError();
        }
        ImGui::SameLine();
        checkboxWithHelp(
            "特殊物品区域自动同步",
            &engine.config().syncSpecialItemRegion,
            "每 500ms 只把背包中 category=24 的特殊物品 region 同步为玩家当前区域。");

        const auto& locations = engine.specialLocations();
        if (!locations.empty() && ImGui::BeginTable(
                "##special_locations",
                4,
                ImGuiTableFlags_Borders |
                    ImGuiTableFlags_RowBg |
                    ImGuiTableFlags_ScrollY,
                ImVec2(0.0f, 175.0f))) {
            ImGui::TableSetupColumn("特殊物品地标", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("距离", ImGuiTableColumnFlags_WidthFixed, 95.0f);
            ImGui::TableSetupColumn("方块坐标", ImGuiTableColumnFlags_WidthFixed, 230.0f);
            ImGui::TableSetupColumn("操作", ImGuiTableColumnFlags_WidthFixed, 105.0f);
            ImGui::TableHeadersRow();
            for (std::size_t index = 0; index < locations.size(); ++index) {
                const auto& location = locations[index];
                ImGui::PushID(static_cast<int>(index));
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(location.name.c_str());
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip(
                        "Beta 原始类型：地标 %d / 特殊图标 %d\n"
                        "名称来自特殊图标类型，不再由地标类型猜测。",
                        location.landmarkType,
                        location.markerType);
                }
                ImGui::TableSetColumnIndex(1);
                ImGui::Text("%.0f 格", location.distanceBlocks);
                ImGui::TableSetColumnIndex(2);
                ImGui::Text(
                    "%d, %d, %d",
                    location.blockX,
                    location.blockY,
                    location.blockZ);
                ImGui::TableSetColumnIndex(3);
                if (ImGui::Button("传送到附近")) {
                    selectedSpecialLocation_ = index;
                    const std::string description =
                        "传送到「" + location.name +
                        "」附近，由游戏正常加载并领取特殊物品";
                    openPending(
                        engine,
                        PendingAction::TeleportSpecial,
                        description.c_str());
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (!lastActionMessage_.empty()) {
            ImGui::TextColored(
                lastActionSucceeded_ ? kGood : kBad,
                "%s",
                lastActionMessage_.c_str());
        }
        ImGui::Separator();
    }

    ImGui::SetNextItemWidth(320);
    ImGui::InputTextWithHint("##item_search", "搜索中文名、英文名或说明", search_.data(), search_.size());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(150);
    if (ImGui::BeginCombo("##group", ItemDatabase::groupName(itemGroup_))) {
        for (const auto group : kGroups) {
            if (ImGui::Selectable(ItemDatabase::groupName(group), itemGroup_ == group)) {
                itemGroup_ = group;
                selectedItem_.reset();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("重建本地数据库")) {
        engine.rebuildItemDatabase();
    }

    const auto results = engine.items().search(search_.data(), itemGroup_);
    ImGui::TextColored(
        kMuted,
        "匹配 %zu / 数据库 %zu；名称资源只用于检索，不能直接写成物品。",
        results.size(),
        engine.items().records().size());

    const float listWidth = std::max(330.0f, ImGui::GetContentRegionAvail().x * 0.38f);
    ImGui::BeginChild("##item_list", ImVec2(listWidth, 0), true);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(results.size()));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto databaseIndex = results[static_cast<std::size_t>(row)];
            const auto& record = engine.items().records()[databaseIndex];
            ImGui::PushID(static_cast<int>(databaseIndex));
            const std::string label =
                std::string(ItemDatabase::groupIcon(record.group)) + " " + record.nameZh;
            if (ImGui::Selectable(
                    label.c_str(),
                    selectedItem_ && *selectedItem_ == databaseIndex,
                    0,
                    ImVec2(0, 28))) {
                selectedItem_ = databaseIndex;
                itemRarity_ = std::clamp(record.rarity + 1, 1, 21);
                itemMaterial_ = -1;
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##item_editor", ImVec2(0, 0), true);
    if (!selectedItem_) {
        ImGui::TextColored(kMuted, "从左侧选择一个条目查看详情。");
        ImGui::EndChild();
        return;
    }
    const auto& record = engine.items().records()[*selectedItem_];
    ImGui::SetWindowFontScale(1.18f);
    ImGui::TextUnformatted(record.nameZh.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextColored(kMuted, "%s · %s", record.nameEn.c_str(), ItemDatabase::groupName(record.group));
    ImGui::Separator();
    ImGui::Text("类型：%d    子类型：%d    默认材质：%d",
                record.category, record.id, record.material);
    if (!record.note.empty()) {
        ImGui::TextWrapped("说明：%s", record.note.c_str());
    }
    if (record.category == 24) {
        ImGui::TextColored(
            kWarn,
            "特殊物品直接写入背包不会补全世界解锁状态，可能无法正常使用。");
        ImGui::TextWrapped(
            "建议使用页面上方的「扫描当前区域」传送到真实地点领取；"
            "区域自动同步适用于已正常获取的特殊物品。");
    }
    if (!record.spawnable) {
        ImGui::Spacing();
        ImGui::TextColored(kWarn, "该条目来自本地语言资源，仅用于名称检索。");
        ImGui::EndChild();
        return;
    }

    ImGui::Spacing();
    ImGui::SetNextItemWidth(160);
    ImGui::InputInt("数量", &itemQuantity_);
    itemQuantity_ = std::clamp(itemQuantity_, 1, 999999);
    ImGui::SetNextItemWidth(160);
    ImGui::SliderInt("星级", &itemRarity_, 1, 21);
    ImGui::SameLine();
    ImGui::TextColored(kMuted, "游戏内部 rarity = %d", itemRarity_ - 1);
    ImGui::SetNextItemWidth(160);
    ImGui::InputInt("Modifier 种子", &itemModifier_);
    ImGui::SetNextItemWidth(160);
    ImGui::InputInt("材质覆盖（-1 默认）", &itemMaterial_);
    itemMaterial_ = std::clamp(itemMaterial_, -1, 255);

    ImGui::Spacing();
    ImGui::SeparatorText("目标");
    ImGui::SetNextItemWidth(130);
    ImGui::InputInt("追加到分页", &targetInventoryTab_);
    targetInventoryTab_ = std::clamp(targetInventoryTab_, 0, 31);
    ImGui::SameLine();
    ImGui::TextColored(kMuted, "0 表示第一个分页");

    if (ImGui::Button("追加到背包", ImVec2(150, 34))) {
        openPending(engine, PendingAction::AppendInventory, "把所选物品追加到背包分页");
    }
    ImGui::SameLine();
    if (ImGui::Button("刷新背包槽位", ImVec2(150, 34))) {
        engine.refreshInventory();
    }

    ImGui::Spacing();
    ImGui::TextColored(kMuted, "选择一个现有槽位后可覆盖：");
    ImGui::BeginChild("##inventory_slots", ImVec2(0, 155), true);
    const auto& inventory = engine.inventory();
    for (std::size_t i = 0; i < inventory.size(); ++i) {
        const auto& slot = inventory[i];
        const std::string label =
            "页 " + std::to_string(slot.tab + 1) +
            " / 槽 " + std::to_string(slot.index + 1) +
            "  " + itemDisplayName(engine, slot.stack.item) +
            "  x" + std::to_string(slot.stack.quantity);
        if (ImGui::Selectable(
                label.c_str(),
                selectedInventory_ && *selectedInventory_ == i)) {
            selectedInventory_ = i;
        }
    }
    ImGui::EndChild();
    if (ImGui::Button("覆盖选中槽位", ImVec2(150, 34))) {
        openPending(engine, PendingAction::OverwriteInventory, "覆盖当前选中的背包槽位");
    }
    if (!lastActionMessage_.empty()) {
        ImGui::TextColored(
            lastActionSucceeded_ ? kGood : kBad,
            "%s",
            lastActionMessage_.c_str());
    }
    ImGui::EndChild();
}

void AppUI::renderEquipment(TrainerEngine& engine) {
    sectionTitle("装备编辑", "直接写入装备槽可绕过常规拖放检查；AOB 补丁则影响正常装备操作。");
    if (!engine.player().valid) {
        ImGui::TextColored(kWarn, "请先进入角色。");
        return;
    }
    if (engine.equipment().empty()) {
        engine.refreshEquipment();
    }

    bool equipPatch = engine.config().equipAnythingPatch;
    if (checkboxWithHelp(
            "任意装备补丁（职业/类型/槽位检查）",
            &equipPatch,
            "把 CanBeEquippedByClass 安全短路为 true；分离进程时自动恢复。")) {
        engine.applyEquipAnything(equipPatch);
    }
    ImGui::SameLine();
    bool regionPatch = engine.config().regionSpawnPatch;
    if (checkboxWithHelp(
            "解除区域生成限制",
            &regionPatch,
            "修改已验证的区域限制跳转；分离进程时自动恢复。")) {
        engine.applyRegionSpawnPatch(regionPatch);
    }
    ImGui::Checkbox("持续把所有已装备物品区域同步为玩家当前区域", &engine.config().syncEquipmentRegion);

    ImGui::Spacing();
    ImGui::BeginChild("##equipment_list", ImVec2(360, 0), true);
    sectionTitle("当前装备");
    for (const auto& slot : engine.equipment()) {
        const std::string label =
            slot.name + "  ·  " + itemDisplayName(engine, slot.item);
        if (ImGui::Selectable(label.c_str(), selectedEquipment_ == slot.index, 0, ImVec2(0, 31))) {
            selectedEquipment_ = slot.index;
        }
    }
    if (ImGui::Button("刷新装备")) {
        engine.refreshEquipment();
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##equipment_editor", ImVec2(0, 0), true);
    sectionTitle("写入所选装备槽");
    if (selectedEquipment_ < engine.equipment().size()) {
        const auto& slot = engine.equipment()[selectedEquipment_];
        ImGui::Text("目标槽：%s", slot.name.c_str());
        ImGui::Text("当前：%s", itemDisplayName(engine, slot.item).c_str());
        ImGui::TextColored(
            kMuted,
            "Type %d / ID %d / 稀有度 %d / 材质 %d",
            slot.item.category,
            slot.item.id,
            slot.item.rarity,
            slot.item.material);
    }
    ImGui::Separator();
    if (!selectedItem_) {
        ImGui::TextWrapped("请先在“物品与背包”页面选择要写入的物品，然后返回本页。");
    } else {
        const auto& record = engine.items().records()[*selectedItem_];
        ImGui::Text("待写入：%s", record.nameZh.c_str());
        ImGui::TextColored(kMuted, "%s", record.nameEn.c_str());
        ImGui::SetNextItemWidth(180);
        ImGui::SliderInt("星级", &itemRarity_, 1, 21);
        ImGui::SetNextItemWidth(180);
        ImGui::InputInt("Modifier", &itemModifier_);
        ImGui::SetNextItemWidth(180);
        ImGui::InputInt("材质（-1 默认）", &itemMaterial_);
        if (ImGui::Button("写入装备槽", ImVec2(160, 36))) {
            openPending(engine, PendingAction::WriteEquipment, "直接覆盖所选装备槽");
        }
        if (!lastActionMessage_.empty()) {
            ImGui::TextColored(
                lastActionSucceeded_ ? kGood : kBad,
                "%s",
                lastActionMessage_.c_str());
        }
    }
    ImGui::Spacing();
    ImGui::TextColored(kWarn, "注意");
    ImGui::TextWrapped(
        "将不匹配的物品写入特殊槽位可能导致模型异常。先使用眼罩/戒指/武器等可恢复槽位测试；"
        "游戏关闭前最好换回正常装备并确认存档可加载。");
    ImGui::EndChild();
}

void AppUI::renderWorld(TrainerEngine& engine) {
    sectionTitle("世界时间与移动", "时间单位由界面转换；坐标以游戏方块为单位。");
    if (!engine.player().valid) {
        ImGui::TextColored(kWarn, "请先进入角色。");
        return;
    }
    if (!editorInitialized_) {
        loadEditorFromSnapshot(engine.player());
    }

    ImGui::BeginChild("##time_control", ImVec2(400, 0), true);
    sectionTitle("时间控制");
    int hour = static_cast<int>(engine.config().timeOfDay / 3'600'000.0f) % 24;
    int minute = static_cast<int>(engine.config().timeOfDay / 60'000.0f) % 60;
    bool changed = false;
    ImGui::SetNextItemWidth(160);
    changed |= ImGui::SliderInt("小时", &hour, 0, 23);
    ImGui::SetNextItemWidth(160);
    changed |= ImGui::SliderInt("分钟", &minute, 0, 59);
    if (changed) {
        engine.config().timeOfDay =
            static_cast<float>(hour * 3'600'000 + minute * 60'000);
        if (engine.config().freezeTime) {
            engine.setWorldTime(engine.config().timeOfDay);
        }
    }
    if (ImGui::Button("清晨 06:00")) {
        engine.config().timeOfDay = 21'600'000.0f;
        engine.setWorldTime(engine.config().timeOfDay);
    }
    ImGui::SameLine();
    if (ImGui::Button("正午 12:00")) {
        engine.config().timeOfDay = 43'200'000.0f;
        engine.setWorldTime(engine.config().timeOfDay);
    }
    if (ImGui::Button("傍晚 18:00")) {
        engine.config().timeOfDay = 64'800'000.0f;
        engine.setWorldTime(engine.config().timeOfDay);
    }
    ImGui::SameLine();
    if (ImGui::Button("深夜 00:00")) {
        engine.config().timeOfDay = 0.0f;
        engine.setWorldTime(engine.config().timeOfDay);
    }
    ImGui::Checkbox("固定为选择时间", &engine.config().freezeTime);
    ImGui::SetNextItemWidth(220);
    ImGui::SliderFloat("时间流速", &engine.config().timeScale, -4.0f, 20.0f, "%.2fx");
    ImGui::TextColored(kMuted, "负数倒流，0 暂停，1 为原速。");
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##teleport", ImVec2(0, 0), true);
    sectionTitle("坐标与传送");
    ImGui::SetNextItemWidth(220);
    ImGui::InputDouble("X", &teleportX_, 1.0, 10.0, "%.3f");
    ImGui::SetNextItemWidth(220);
    ImGui::InputDouble("Y", &teleportY_, 1.0, 10.0, "%.3f");
    ImGui::SetNextItemWidth(220);
    ImGui::InputDouble("Z", &teleportZ_, 1.0, 10.0, "%.3f");
    if (ImGui::Button("读取当前坐标")) {
        teleportX_ = engine.player().blockX;
        teleportY_ = engine.player().blockY;
        teleportZ_ = engine.player().blockZ;
    }
    ImGui::SameLine();
    if (ImGui::Button("传送到输入坐标")) {
        openPending(engine, PendingAction::Teleport, "传送到输入的世界坐标");
    }

    ImGui::Spacing();
    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("快速移动步长", &engine.config().teleportStepBlocks, 1.0f, 10.0f, "%.1f");
    const double step = std::max(0.1f, engine.config().teleportStepBlocks);
    if (ImGui::Button("-X")) engine.nudgeBlocks(-step, 0, 0);
    ImGui::SameLine();
    if (ImGui::Button("+X")) engine.nudgeBlocks(step, 0, 0);
    ImGui::SameLine();
    if (ImGui::Button("-Y")) engine.nudgeBlocks(0, -step, 0);
    ImGui::SameLine();
    if (ImGui::Button("+Y")) engine.nudgeBlocks(0, step, 0);
    ImGui::SameLine();
    if (ImGui::Button("+Z")) engine.nudgeBlocks(0, 0, step);

    ImGui::Spacing();
    if (ImGui::Button("记录当前位置")) {
        engine.saveCurrentPosition();
    }
    ImGui::SameLine();
    if (ImGui::Button("回到记录点")) {
        engine.teleportSavedPosition();
    }
    ImGui::TextColored(
        kMuted,
        "记录点：%s, %s, %s",
        formatFloat(engine.config().savedX).c_str(),
        formatFloat(engine.config().savedY).c_str(),
        formatFloat(engine.config().savedZ).c_str());
    ImGui::EndChild();
}

void AppUI::renderFeatures(TrainerEngine& engine) {
    sectionTitle("常用功能", "持续功能每 100–750ms 维护一次，尽量减少对游戏帧率的影响。");
    ImGui::BeginChild("##features_left", ImVec2(440, 0), true);
    sectionTitle("角色增强");
    checkboxWithHelp("无敌模式", &engine.config().godMode, "持续把 HP 写为至少 999999。");
    checkboxWithHelp("无限耐力", &engine.config().infiniteStamina, "持续恢复 stamina。");
    checkboxWithHelp(
        "无限弹药/消耗品",
        &engine.config().infiniteAmmo,
        "把箭矢、箭袋与消耗品堆叠数量补到 99。");
    bool noRSkillCooldown = engine.config().noRSkillCooldownPatch;
    if (checkboxWithHelp(
            "R 技能无冷却",
            &noRSkillCooldown,
            "将 Beta 的终极技能冷却查询安全短路为 0；分离进程时自动恢复。")) {
        engine.applyNoRSkillCooldown(noRSkillCooldown);
    }
    bool freeCrafting = engine.config().freeCraftingPatch;
    if (checkboxWithHelp(
            "制作不消耗材料（零材料可制作）",
            &freeCrafting,
            "同时绕过配方材料数量检查，并跳过制作完成时的材料扣除；"
            "两处补丁会成对启用或回滚。")) {
        engine.applyFreeCrafting(freeCrafting);
    }
    checkboxWithHelp(
        "装备区域自动同步",
        &engine.config().syncEquipmentRegion,
        "每 500ms 将所有装备的 region 改为玩家当前区域。");
    checkboxWithHelp(
        "特殊物品区域自动同步",
        &engine.config().syncSpecialItemRegion,
        "每 500ms 只同步背包中 category=24 的特殊物品。");
    ImGui::Spacing();
    ImGui::TextColored(kMuted, "资源目标值");
    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("无敌/锁血 HP", &engine.config().healthValue);
    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("法力目标", &engine.config().manaValue);
    ImGui::SetNextItemWidth(180);
    ImGui::InputFloat("耐力目标", &engine.config().staminaValue);
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##features_right", ImVec2(0, 0), true);
    sectionTitle("怪物控制");
    checkboxWithHelp(
        "怪物不攻击",
        &engine.config().peaceful,
        "把当前已加载非玩家实体的 hostility 写为 neutral；换区后会继续处理新实体。");
    checkboxWithHelp(
        "杀戮光环",
        &engine.config().killAura,
        "只处理 hostility 非 0 且在半径内的实体。");
    ImGui::SetNextItemWidth(220);
    ImGui::SliderFloat("光环半径（方块）", &engine.config().auraRadiusBlocks, 1.0f, 100.0f, "%.1f");
    ImGui::Spacing();
    ImGui::TextColored(kWarn, "单人游戏建议");
    ImGui::TextWrapped(
        "这些功能会直接改变当前世界实体状态。多人联机中可能导致不同步，"
        "本项目不包含反作弊绕过，也不建议用于公共或他人主机。");
    ImGui::EndChild();
}

void AppUI::renderSettings(TrainerEngine& engine) {
    sectionTitle("设置与热键", "配置保存到程序目录 config/trainer.json。");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText(
            "游戏目录",
            gameDirectory_.data(),
            gameDirectory_.size())) {
        engine.config().gameDirectory = gameDirectory_.data();
    }
    ImGui::Checkbox("启动后自动附加", &engine.config().autoAttach);
    ImGui::SameLine();
    ImGui::Checkbox("危险写入前确认", &engine.config().confirmation);
    if (ImGui::Button("启动游戏")) {
        engine.launchGame();
    }
    ImGui::SameLine();
    if (ImGui::Button("保存配置")) {
        engine.saveConfig();
    }
    ImGui::SameLine();
    if (ImGui::Button("加载配置")) {
        engine.loadConfig();
    }

    ImGui::Spacing();
    ImGui::SeparatorText("热键绑定");
    ImGui::TextColored(
        kMuted,
        "点击当前按键按钮后，直接按键盘上的目标键；Esc 取消捕获。默认全部未绑定。");
    hotkeyBindingRow(engine, "附加/分离", engine.config().hotkeys.attach);
    hotkeyBindingRow(engine, "无敌", engine.config().hotkeys.godMode);
    hotkeyBindingRow(engine, "无限耐力", engine.config().hotkeys.infiniteStamina);
    hotkeyBindingRow(
        engine,
        "R 技能无冷却",
        engine.config().hotkeys.noRSkillCooldown);
    hotkeyBindingRow(
        engine,
        "制作不消耗材料",
        engine.config().hotkeys.freeCrafting);
    hotkeyBindingRow(engine, "固定时间", engine.config().hotkeys.freezeTime);
    hotkeyBindingRow(engine, "和平模式", engine.config().hotkeys.peaceful);
    hotkeyBindingRow(engine, "杀戮光环", engine.config().hotkeys.killAura);
    hotkeyBindingRow(engine, "返回记录点", engine.config().hotkeys.teleportSaved);
    if (hotkeyCaptureTarget_) {
        ImGui::TextColored(
            kAccent,
            "正在绑定“%s”，修改器功能热键已暂时停用。",
            hotkeyCaptureLabel_.c_str());
    }

    ImGui::Spacing();
    ImGui::SeparatorText("诊断");
    const auto& pointers = engine.pointers();
    ImGui::Text("配置：%s", pointers.profileName.empty() ? "未识别" : pointers.profileName.c_str());
    ImGui::Text("签名：%s", pointers.signatureVerified ? "通过" : "未通过");
    ImGui::Text("Game* 存储：0x%llX", static_cast<unsigned long long>(pointers.gamePointerStorage));
    ImGui::Text("Game：0x%llX", static_cast<unsigned long long>(pointers.game));
    ImGui::Text("World：0x%llX", static_cast<unsigned long long>(pointers.world));
    ImGui::Text("Player：0x%llX", static_cast<unsigned long long>(pointers.player));
    if (!engine.lastError().empty()) {
        ImGui::TextColored(kBad, "最近错误：%s", engine.lastError().c_str());
    }
}

void AppUI::renderLogs() {
    sectionTitle("运行日志", "错误、扫描结果、补丁状态和写入操作都会记录到 logs/trainer.log。");
    if (ImGui::Button("清空界面日志")) {
        logger_.clear();
    }
    ImGui::SameLine();
    ImGui::TextColored(kMuted, "磁盘日志不会被清空。");
    ImGui::BeginChild("##log_list", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
    const auto entries = logger_.entries();
    for (const auto& entry : entries) {
        ImVec4 color = kMuted;
        const char* prefix = "INFO";
        switch (entry.level) {
        case LogLevel::Info: color = kGood; prefix = "INFO"; break;
        case LogLevel::Warning: color = kWarn; prefix = "WARN"; break;
        case LogLevel::Error: color = kBad; prefix = "ERROR"; break;
        case LogLevel::Debug: color = kAccent; prefix = "DEBUG"; break;
        }
        ImGui::TextColored(color, "[%s] [%s]", entry.timestamp.c_str(), prefix);
        ImGui::SameLine();
        ImGui::TextUnformatted(entry.message.c_str());
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
}

void AppUI::openPending(
    TrainerEngine& engine,
    PendingAction action,
    const char* description) {
    pending_ = action;
    pendingDescription_ = description;
    if (!engine.config().confirmation) {
        executePending(engine);
        return;
    }
    // This function is called from nested child windows. OpenPopup must run in
    // the same root ID scope as BeginPopupModal, so defer it to renderConfirmation.
    requestConfirmationPopup_ = true;
}

void AppUI::renderConfirmation(TrainerEngine& engine) {
    if (requestConfirmationPopup_) {
        ImGui::OpenPopup("确认写入");
        requestConfirmationPopup_ = false;
    }
    if (ImGui::BeginPopupModal(
            "确认写入",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(kWarn, "即将修改游戏内存");
        ImGui::TextWrapped("%s。", pendingDescription_.c_str());
        ImGui::TextWrapped("请确认当前版本签名已通过，并已备份需要保留的存档。");
        ImGui::Spacing();
        if (ImGui::Button("确认", ImVec2(120, 34))) {
            executePending(engine);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("取消", ImVec2(120, 34))) {
            pending_ = PendingAction::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void AppUI::executePending(TrainerEngine& engine) {
    const auto item = selectedRawItem(engine);
    bool success = false;
    const char* successMessage = nullptr;
    const char* invalidMessage = nullptr;
    switch (pending_) {
    case PendingAction::OverwriteInventory:
        if (item && selectedInventory_) {
            success = engine.writeInventorySlot(*selectedInventory_, *item, itemQuantity_);
            successMessage = "物品已覆盖到选中的背包槽位。";
        } else {
            invalidMessage = "请先选择可生成物品和一个有效背包槽位。";
        }
        break;
    case PendingAction::AppendInventory:
        if (item) {
            success = engine.appendInventoryItem(
                static_cast<std::size_t>(std::max(targetInventoryTab_, 0)),
                *item,
                itemQuantity_);
            successMessage = "物品已追加到背包。";
        } else {
            invalidMessage = "请先进入角色并选择一个可生成的物品。";
        }
        break;
    case PendingAction::WriteEquipment:
        if (item) {
            success = engine.writeEquipmentSlot(selectedEquipment_, *item);
            successMessage = "物品已写入选中的装备槽。";
        } else {
            invalidMessage = "请先进入角色并选择一个可生成的物品。";
        }
        break;
    case PendingAction::Teleport:
        success = engine.teleportBlocks(teleportX_, teleportY_, teleportZ_);
        successMessage = "传送坐标已写入。";
        break;
    case PendingAction::TeleportSpecial:
        if (selectedSpecialLocation_) {
            success = engine.teleportToSpecialLocation(*selectedSpecialLocation_);
            successMessage = "已传送到特殊物品地标附近。";
        } else {
            invalidMessage = "请先扫描并选择一个特殊物品地标。";
        }
        break;
    case PendingAction::None:
        break;
    }
    if (pending_ != PendingAction::None) {
        lastActionSucceeded_ = success;
        if (success) {
            lastActionMessage_ = successMessage ? successMessage : "操作成功。";
        } else if (invalidMessage) {
            lastActionMessage_ = invalidMessage;
        } else if (!engine.lastError().empty()) {
            lastActionMessage_ = "操作失败：" + engine.lastError();
        } else {
            lastActionMessage_ = "操作失败，请查看日志。";
        }
    }
    pending_ = PendingAction::None;
}

} // namespace cw
