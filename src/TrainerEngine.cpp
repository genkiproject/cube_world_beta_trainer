#include "TrainerEngine.h"

#include "SignatureScanner.h"

#include <Windows.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_set>

namespace cw {
namespace {

constexpr std::string_view kGamePointerPattern =
    "48 8B 0D ?? ?? ?? ?? 0F B6 D3 E8 ?? ?? ?? ?? 33 C0 48 8B 5C 24 30";
constexpr std::string_view kAppearanceGeneratorPattern =
    "40 55 57 48 8D AC 24 C8 DC FF FF B8 38 24 00 00 E8 ?? ?? ?? ?? "
    "48 2B E0 44 0F 29 9C 24 B0 23 00 00";
constexpr std::string_view kRegionResolverPattern =
    "40 53 55 56 57 41 54 41 56 41 57 48 83 EC 40 48 8B 05 ?? ?? ?? ?? "
    "48 33 C4 48 89 44 24 38 41 8B F9 41 8B F0 48 8B DA 48 8B E9";
constexpr float kMillisecondsPerDay = 86'400'000.0f;

const char* specialLocationName(std::int32_t markerType) {
    switch (markerType) {
    // These values are the Beta map's secondary/overlay icon switch, not
    // ItemRaw::id and not the base landmark type at node payload +0x10.
    case 6: return "滑翔翼";
    case 7: return "船";
    case 8: return "攀爬钉";
    case 9: return "缰绳";
    case 10: return "神圣竖琴";
    case 11: return "口哨 / 长笛类特殊物品";
    case 12: return "精灵铃";
    case 13: return "寻宝精灵";
    default: return nullptr;
    }
}

std::string narrow(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int count = WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
        nullptr, 0, nullptr, nullptr);
    std::string output(static_cast<std::size_t>(count), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
        output.data(), count, nullptr, nullptr);
    return output;
}

std::wstring widen(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int count = MultiByteToWideChar(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    std::wstring output(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), output.data(), count);
    return output;
}

bool plausiblePointer(const ProcessMemory& memory, std::uint64_t pointer, std::size_t bytes = 8) {
    return pointer >= 0x10000 &&
           pointer < 0x00007FFFFFFFFFFFULL &&
           memory.readable(pointer, bytes);
}

class ScopedTargetThreadSuspension {
public:
    explicit ScopedTargetThreadSuspension(DWORD processId) {
        const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return;
        }
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        if (Thread32First(snapshot, &entry)) {
            do {
                if (entry.th32OwnerProcessID != processId) {
                    continue;
                }
                const HANDLE thread = OpenThread(
                    THREAD_SUSPEND_RESUME,
                    FALSE,
                    entry.th32ThreadID);
                if (!thread) {
                    continue;
                }
                if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
                    CloseHandle(thread);
                    continue;
                }
                threads_.push_back(thread);
            } while (Thread32Next(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }

    ~ScopedTargetThreadSuspension() {
        for (auto it = threads_.rbegin(); it != threads_.rend(); ++it) {
            ResumeThread(*it);
            CloseHandle(*it);
        }
    }

    ScopedTargetThreadSuspension(const ScopedTargetThreadSuspension&) = delete;
    ScopedTargetThreadSuspension& operator=(const ScopedTargetThreadSuspension&) = delete;

private:
    std::vector<HANDLE> threads_;
};

float wrapTime(float value) {
    value = std::fmod(value, kMillisecondsPerDay);
    if (value < 0.0f) {
        value += kMillisecondsPerDay;
    }
    return value;
}

bool plausibleAppearance(const layout::AppearanceRaw& appearance) {
    for (const float value : {
             appearance.graphicsScale,
             appearance.hitboxScale,
             appearance.physicsScale,
             appearance.headScale,
             appearance.chestScale,
             appearance.handsScale,
             appearance.feetScale,
             appearance.unknownScale,
             appearance.weaponScale,
             appearance.tailScale,
             appearance.shoulderScale,
             appearance.wingsScale,
             appearance.handsRotation.x,
             appearance.handsRotation.y,
             appearance.handsRotation.z,
             appearance.wingsRotation.x,
             appearance.wingsRotation.y,
             appearance.wingsRotation.z,
             appearance.chestPosition.x,
             appearance.chestPosition.y,
             appearance.chestPosition.z,
             appearance.headPosition.x,
             appearance.headPosition.y,
             appearance.headPosition.z,
             appearance.handsPosition.x,
             appearance.handsPosition.y,
             appearance.handsPosition.z,
             appearance.feetPosition.x,
             appearance.feetPosition.y,
             appearance.feetPosition.z,
             appearance.unknownPosition.x,
             appearance.unknownPosition.y,
             appearance.unknownPosition.z,
             appearance.wingsPosition.x,
             appearance.wingsPosition.y,
             appearance.wingsPosition.z}) {
        if (!std::isfinite(value) || std::abs(value) > 1'000'000.0f) {
            return false;
        }
    }
    return true;
}

const std::array<const char*, layout::kEquipmentSlotCount> kEquipmentNames{
    "眼罩/隐藏槽", "颈部", "胸甲", "脚部", "手部", "肩部",
    "左手武器", "右手武器", "左戒指", "右戒指", "宠物"
};

} // namespace

TrainerEngine::TrainerEngine(
    Logger& logger,
    const std::filesystem::path& applicationDirectory)
    : logger_(logger),
      applicationDirectory_(applicationDirectory),
      memory_(logger),
      patches_(memory_, logger),
      items_(logger) {}

bool TrainerEngine::initialize() {
    std::error_code error;
    std::filesystem::create_directories(applicationDirectory_ / "config", error);
    std::filesystem::create_directories(applicationDirectory_ / "cache", error);
    std::filesystem::create_directories(applicationDirectory_ / "logs", error);

    std::string configError;
    if (std::filesystem::exists(configFile()) && !config_.load(configFile(), configError)) {
        logger_.warn("配置加载失败，将使用默认值: " + configError);
    }
    items_.initialize(std::filesystem::path(widen(config_.gameDirectory)), cacheFile());
    if (config_.autoAttach) {
        attach(false);
    }
    return true;
}

std::filesystem::path TrainerEngine::configFile() const {
    return applicationDirectory_ / "config" / "trainer.json";
}

std::filesystem::path TrainerEngine::cacheFile() const {
    return applicationDirectory_ / "cache" / "item_database.json";
}

bool TrainerEngine::attach(bool reportMissingProcess) {
    lastError_.clear();
    if (!memory_.attach({L"cubeworld.exe", L"cubeworld_cn_V1.4.exe"})) {
        if (reportMissingProcess) {
            setError("没有找到可附加的 Cube World 进程。");
        }
        return false;
    }
    if (!resolvePointers()) {
        memory_.detach();
        return false;
    }
    refreshPointerChain();
    refreshPlayer();
    refreshInventory();
    refreshEquipment();

    applyConfiguredPatches();
    return true;
}

void TrainerEngine::detach() {
    if (memory_.attached()) {
        patches_.restoreAll();
    }
    patches_.reset();
    memory_.detach();
    pointers_ = {};
    player_ = {};
    inventory_.clear();
    equipment_.clear();
    appearanceSources_.clear();
    specialLocations_.clear();
    virtualTimeInitialized_ = false;
    logger_.info("已与游戏进程分离。");
}

bool TrainerEngine::rescan() {
    if (!memory_.attached()) {
        return attach();
    }
    if (!patches_.restoreAll()) {
        setError("重扫前无法恢复已启用的代码补丁；为避免丢失恢复地址，已取消重扫。");
        return false;
    }
    patches_.reset();
    pointers_ = {};
    appearanceSources_.clear();
    specialLocations_.clear();
    if (!resolvePointers()) {
        return false;
    }
    if (!refreshPointerChain()) {
        return false;
    }
    applyConfiguredPatches();
    return true;
}

bool TrainerEngine::resolvePointers() {
    SignatureScanner scanner(memory_);
    const auto instruction = scanner.scan(kGamePointerPattern);
    if (!instruction) {
        setError("无法定位 Game* 特征码；该可执行文件版本不受支持，已禁止写入。");
        return false;
    }
    const auto storage = scanner.resolveRipRelative(*instruction, 3, 7);
    if (!storage) {
        setError("Game* RIP 相对地址解析失败。");
        return false;
    }

    pointers_.gamePointerStorage = *storage;
    pointers_.signatureVerified =
        *storage == memory_.mainModule().base + layout::kExpectedGamePointerRva;
    pointers_.profileName = "Cube World Beta/Steam 2019 x64";
    if (!pointers_.signatureVerified) {
        setError("特征码命中，但解析出的版本指纹与已验证构建不一致，已禁止写入。");
        return false;
    }

    const auto appearanceGenerator = scanner.scan(kAppearanceGeneratorPattern);
    if (appearanceGenerator &&
        *appearanceGenerator ==
            memory_.mainModule().base + layout::kExpectedAppearanceGeneratorRva) {
        pointers_.appearanceGenerator = *appearanceGenerator;
    } else {
        logger_.warn("Beta 外观生成器特征码未通过 RVA 双重校验；种族外观重建将被禁用。");
    }

    const auto regionResolver = scanner.scan(kRegionResolverPattern);
    if (regionResolver &&
        *regionResolver ==
            memory_.mainModule().base + layout::kExpectedRegionResolverRva) {
        pointers_.regionResolver = *regionResolver;
    } else {
        logger_.warn("Beta 坐标区域解析器特征码未通过 RVA 双重校验；特殊地标扫描将被禁用。");
    }

    std::ostringstream stream;
    stream << "版本签名验证通过，Game* 存储地址: 0x" << std::hex << *storage;
    logger_.info(stream.str());
    if (pointers_.appearanceGenerator != 0) {
        logger_.info("Beta 外观生成器签名验证通过。");
    }
    if (pointers_.regionResolver != 0) {
        logger_.info("Beta 坐标区域解析器签名验证通过。");
    }
    patches_.resolveDefaults();
    return true;
}

bool TrainerEngine::refreshPointerChain() {
    if (!memory_.attached() ||
        pointers_.gamePointerStorage == 0 ||
        !pointers_.signatureVerified) {
        return false;
    }

    const auto game = memory_.read<std::uint64_t>(pointers_.gamePointerStorage);
    if (!game || !plausiblePointer(memory_, *game, 0x10)) {
        pointers_.game = 0;
        pointers_.world = 0;
        pointers_.player = 0;
        return false;
    }
    const auto world = memory_.read<std::uint64_t>(*game + layout::kGameWorld);
    if (!world || !plausiblePointer(memory_, *world, 0x450)) {
        pointers_.game = *game;
        pointers_.world = 0;
        pointers_.player = 0;
        return false;
    }
    const auto player = memory_.read<std::uint64_t>(*world + layout::kWorldLocalCreature);
    if (!player || !plausiblePointer(memory_, *player, 0xAB8)) {
        pointers_.game = *game;
        pointers_.world = *world;
        pointers_.player = 0;
        return false;
    }
    pointers_.game = *game;
    pointers_.world = *world;
    pointers_.player = *player;
    return true;
}

bool TrainerEngine::refreshPlayer() {
    if (!refreshPointerChain()) {
        player_.valid = false;
        return false;
    }
    const auto base = pointers_.player;
    const auto health = memory_.read<float>(base + layout::kCreatureHealth);
    const auto mana = memory_.read<float>(base + layout::kCreatureMana);
    const auto stamina = memory_.read<float>(base + layout::kCreatureStamina);
    const auto level = memory_.read<std::uint32_t>(base + layout::kCreatureLevel);
    const auto experience = memory_.read<std::int32_t>(base + layout::kCreatureExperience);
    const auto race = memory_.read<std::uint32_t>(base + layout::kCreatureRace);
    const auto classType = memory_.read<std::uint8_t>(base + layout::kCreatureClass);
    const auto specialization =
        memory_.read<std::int8_t>(base + layout::kCreatureSpecialization);
    const auto gold = memory_.read<std::int32_t>(base + layout::kCreatureGold);
    const auto region = memory_.read<layout::Vec2i>(base + layout::kCreatureRegion);
    const auto position = memory_.read<layout::Vec3i64>(base + layout::kCreaturePosition);
    const auto day = memory_.read<std::int32_t>(pointers_.world + layout::kWorldDay);
    const auto time = memory_.read<float>(pointers_.world + layout::kWorldTime);
    std::array<char, 17> name{};
    memory_.readRaw(base + layout::kCreatureName, name.data(), 16);

    if (!health || !mana || !stamina || !level || !experience ||
        !race || !classType || !specialization || !gold ||
        !region || !position || !day || !time) {
        player_.valid = false;
        return false;
    }

    player_.valid = true;
    player_.name = name.data();
    player_.health = *health;
    player_.mana = *mana;
    player_.stamina = *stamina;
    player_.level = *level;
    player_.experience = *experience;
    player_.race = *race;
    player_.classType = *classType;
    player_.specialization = *specialization;
    player_.gold = *gold;
    player_.region = *region;
    player_.rawPosition = *position;
    player_.blockX = static_cast<double>(position->x) / layout::kDotsPerBlock;
    player_.blockY = static_cast<double>(position->y) / layout::kDotsPerBlock;
    player_.blockZ = static_cast<double>(position->z) / layout::kDotsPerBlock;
    player_.worldDay = *day;
    player_.worldTime = *time;
    return true;
}

void TrainerEngine::update(float deltaSeconds) {
    processHotkeys();
    if (memory_.handle() && !memory_.alive()) {
        patches_.reset();
        memory_.detach();
        pointers_ = {};
        player_ = {};
        inventory_.clear();
        equipment_.clear();
        appearanceSources_.clear();
        specialLocations_.clear();
        logger_.warn("游戏进程已退出，等待自动重新附加。");
    }

    if (!memory_.attached()) {
        autoAttachTimer_ += deltaSeconds;
        if (config_.autoAttach && autoAttachTimer_ >= 2.0f) {
            autoAttachTimer_ = 0.0f;
            attach(false);
        }
        return;
    }

    snapshotTimer_ += deltaSeconds;
    if (snapshotTimer_ >= 0.10f) {
        snapshotTimer_ = 0.0f;
        refreshPlayer();
    }
    applyContinuousFeatures(deltaSeconds);
}

void TrainerEngine::applyContinuousFeatures(float deltaSeconds) {
    if (!player_.valid || !pointers_.signatureVerified) {
        return;
    }

    if (config_.godMode || config_.lockHealth) {
        const float health = config_.godMode
                                 ? std::max(config_.healthValue, 999'999.0f)
                                 : config_.healthValue;
        memory_.write(pointers_.player + layout::kCreatureHealth, health);
    }
    if (config_.lockMana) {
        memory_.write(pointers_.player + layout::kCreatureMana, config_.manaValue);
    }
    if (config_.infiniteStamina) {
        memory_.write(pointers_.player + layout::kCreatureStamina, config_.staminaValue);
    }

    if (config_.freezeTime) {
        virtualTimeInitialized_ = false;
        setWorldTime(config_.timeOfDay);
    } else if (std::abs(config_.timeScale - 1.0f) > 0.001f) {
        if (!virtualTimeInitialized_) {
            virtualWorldTime_ = player_.worldTime;
            virtualTimeInitialized_ = true;
        }
        virtualWorldTime_ = wrapTime(
            virtualWorldTime_ + deltaSeconds * 1000.0f * config_.timeScale);
        setWorldTime(virtualWorldTime_);
    } else {
        virtualTimeInitialized_ = false;
    }

    creatureTimer_ += deltaSeconds;
    if ((config_.peaceful || config_.killAura) && creatureTimer_ >= 0.15f) {
        creatureTimer_ = 0.0f;
        applyCreatureFeatures();
    }

    inventoryTimer_ += deltaSeconds;
    if (config_.infiniteAmmo && inventoryTimer_ >= 0.75f) {
        inventoryTimer_ = 0.0f;
        replenishAmmo();
    }

    regionSyncTimer_ += deltaSeconds;
    if ((config_.syncEquipmentRegion || config_.syncSpecialItemRegion) &&
        regionSyncTimer_ >= 0.50f) {
        regionSyncTimer_ = 0.0f;
        if (config_.syncEquipmentRegion) {
            syncEquipmentRegions();
        }
        if (config_.syncSpecialItemRegion) {
            syncSpecialItemRegions();
        }
    }
}

std::vector<std::uint64_t> TrainerEngine::enumerateCreatures(std::size_t maximum) const {
    std::vector<std::uint64_t> creatures;
    if (!pointers_.world || maximum == 0) {
        return creatures;
    }
    const auto list = memory_.read<layout::RemoteList>(
        pointers_.world + layout::kWorldCreatures);
    if (!list || !plausiblePointer(memory_, list->head, 24) || list->size > maximum) {
        return creatures;
    }

    auto node = memory_.read<std::uint64_t>(list->head);
    std::size_t visited = 0;
    while (node && *node != list->head && visited < std::min<std::size_t>(list->size, maximum)) {
        if (!plausiblePointer(memory_, *node, 24)) {
            break;
        }
        const auto creature = memory_.read<std::uint64_t>(*node + 16);
        if (creature && plausiblePointer(memory_, *creature, 0x190)) {
            creatures.push_back(*creature);
        }
        node = memory_.read<std::uint64_t>(*node);
        ++visited;
    }
    return creatures;
}

bool TrainerEngine::refreshAppearanceSources() {
    appearanceSources_.clear();
    if (!refreshPlayer()) {
        setError("尚未进入可读取外观的角色。");
        return false;
    }

    for (const auto creature : enumerateCreatures()) {
        if (creature == pointers_.player) {
            continue;
        }
        const auto appearance = memory_.read<layout::AppearanceRaw>(
            creature + layout::kCreatureAppearance);
        const auto race = memory_.read<std::uint32_t>(
            creature + layout::kCreatureRace);
        const auto classType = memory_.read<std::uint8_t>(
            creature + layout::kCreatureClass);
        const auto specialization = memory_.read<std::int8_t>(
            creature + layout::kCreatureSpecialization);
        const auto position = memory_.read<layout::Vec3i64>(
            creature + layout::kCreaturePosition);
        if (!appearance || !race || !classType || !specialization || !position ||
            !plausibleAppearance(*appearance)) {
            continue;
        }

        std::array<char, 17> rawName{};
        memory_.readRaw(creature + layout::kCreatureName, rawName.data(), 16);
        std::string name(rawName.data());
        for (char& character : name) {
            if (static_cast<unsigned char>(character) < 0x20) {
                character = '?';
            }
        }
        if (name.empty()) {
            name = "未命名实体";
        }

        const double dx =
            static_cast<double>(position->x) - static_cast<double>(player_.rawPosition.x);
        const double dy =
            static_cast<double>(position->y) - static_cast<double>(player_.rawPosition.y);
        const double dz =
            static_cast<double>(position->z) - static_cast<double>(player_.rawPosition.z);
        const double distance =
            std::sqrt(dx * dx + dy * dy + dz * dz) /
            static_cast<double>(layout::kDotsPerBlock);

        appearanceSources_.push_back({
            creature,
            std::move(name),
            *race,
            *classType,
            *specialization,
            distance,
            *appearance
        });
    }

    std::sort(
        appearanceSources_.begin(),
        appearanceSources_.end(),
        [](const AppearanceSource& left, const AppearanceSource& right) {
            return left.distanceBlocks < right.distanceBlocks;
        });
    if (appearanceSources_.size() > 128) {
        appearanceSources_.resize(128);
    }
    logger_.info(
        "已读取 " + std::to_string(appearanceSources_.size()) +
        " 个附近实体的 Beta 外观模板。");
    return true;
}

bool TrainerEngine::refreshSpecialLocations() {
    specialLocations_.clear();
    lastError_.clear();
    if (!refreshPlayer()) {
        setError("请先进入角色，再扫描当前区域的特殊物品。");
        return false;
    }
    if (pointers_.regionResolver == 0) {
        setError("当前可执行文件的 Beta 坐标区域解析器未通过签名校验。");
        return false;
    }

    const auto worldMap = memory_.read<std::uint64_t>(
        pointers_.game + layout::kGameWorldMap);
    if (!worldMap || !plausiblePointer(memory_, *worldMap, 0x1F0)) {
        setError(
            "WorldMap 尚不可读取；这与 NPC 揭示状态无关，请打开一次地图以生成当前瓦片。");
        return false;
    }

    struct RawLocation {
        std::int32_t landmarkType{};
        std::int32_t specialType{};
        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
    };
    std::vector<RawLocation> candidates;
    constexpr std::size_t kMaximumMapTiles = 16'384;
    constexpr std::size_t kMaximumLocationsPerTile = 4'096;

    {
        // WorldMap is maintained by a dedicated game thread. Freeze the target
        // briefly while copying its MSVC tree/list nodes so no iterator can be
        // invalidated halfway through an external read.
        ScopedTargetThreadSuspension suspension(memory_.processId());
        const auto tree = memory_.read<layout::RemoteTree>(
            *worldMap + layout::kWorldMapTileCache);
        if (!tree ||
            !plausiblePointer(memory_, tree->head, 0x20) ||
            tree->size > kMaximumMapTiles) {
            setError("WorldMap 瓦片缓存校验失败；请关闭并重新打开地图后重试。");
            return false;
        }
        if (tree->size == 0) {
            setError(
                "地图瓦片缓存为空；无需询问 NPC，请打开地图并在玩家附近停留片刻。");
            return false;
        }

        const auto root = memory_.read<std::uint64_t>(tree->head + 0x08);
        if (!root) {
            setError("无法读取 WorldMap 瓦片树根节点。");
            return false;
        }

        std::vector<std::uint64_t> pending{*root};
        std::unordered_set<std::uint64_t> visitedNodes;
        std::unordered_set<std::uint64_t> visitedTiles;
        std::set<std::tuple<
            std::int32_t,
            std::int32_t,
            std::int32_t,
            std::int32_t,
            std::int32_t>>
            uniqueLocations;

        while (!pending.empty() && visitedNodes.size() <= tree->size) {
            const auto node = pending.back();
            pending.pop_back();
            if (!plausiblePointer(memory_, node, 0x38) ||
                !visitedNodes.insert(node).second) {
                continue;
            }
            const auto isNil = memory_.read<std::uint8_t>(node + 0x19);
            if (!isNil || *isNil != 0) {
                continue;
            }

            const auto left = memory_.read<std::uint64_t>(node);
            const auto right = memory_.read<std::uint64_t>(node + 0x10);
            if (left) pending.push_back(*left);
            if (right) pending.push_back(*right);

            const auto tile = memory_.read<std::uint64_t>(
                node + layout::kMapTreeNodeValue);
            if (!tile ||
                !plausiblePointer(memory_, *tile, 0x50) ||
                !visitedTiles.insert(*tile).second) {
                continue;
            }
            const auto list = memory_.read<layout::RemoteList>(
                *tile + layout::kMapTileSpecialLocations);
            if (!list ||
                !plausiblePointer(memory_, list->head, 0x10) ||
                list->size > kMaximumLocationsPerTile) {
                continue;
            }

            auto locationNode = memory_.read<std::uint64_t>(list->head);
            std::size_t count = 0;
            while (locationNode &&
                   *locationNode != list->head &&
                   count < list->size) {
                if (!plausiblePointer(memory_, *locationNode, 0x48)) {
                    break;
                }
                const auto landmarkType = memory_.read<std::int32_t>(
                    *locationNode + layout::kMapLocationLandmarkType);
                const auto specialType = memory_.read<std::int32_t>(
                    *locationNode + layout::kMapLocationSpecialType);
                const auto x = memory_.read<std::int32_t>(
                    *locationNode + layout::kMapLocationX);
                const auto y = memory_.read<std::int32_t>(
                    *locationNode + layout::kMapLocationY);
                const auto z = memory_.read<std::int32_t>(
                    *locationNode + layout::kMapLocationZ);
                if (landmarkType && specialType && x && y && z &&
                    specialLocationName(*specialType) != nullptr &&
                    std::abs(static_cast<std::int64_t>(*x)) <= 1'000'000'000LL &&
                    std::abs(static_cast<std::int64_t>(*y)) <= 1'000'000'000LL &&
                    std::abs(static_cast<std::int64_t>(*z)) <= 10'000'000LL &&
                    uniqueLocations.emplace(
                        *landmarkType,
                        *specialType,
                        *x,
                        *y,
                        *z).second) {
                    candidates.push_back({
                        *landmarkType,
                        *specialType,
                        *x,
                        *y,
                        *z});
                }
                locationNode = memory_.read<std::uint64_t>(*locationNode);
                ++count;
            }
        }
    }

    if (candidates.empty()) {
        setError(
            "已直接检查原始地标记录，但当前已生成瓦片中没有特殊物品；"
            "无需询问 NPC，可打开地图并在玩家附近停留片刻后重试。");
        return false;
    }

    // Region resolution is an intentional game-code call per marker. Keep a
    // strict upper bound for heavily explored saves and prioritize locations
    // closest to the player, which are the only plausible current-land hits.
    std::sort(
        candidates.begin(),
        candidates.end(),
        [&](const RawLocation& left, const RawLocation& right) {
            const double leftX = static_cast<double>(left.x) - player_.blockX;
            const double leftY = static_cast<double>(left.y) - player_.blockY;
            const double rightX = static_cast<double>(right.x) - player_.blockX;
            const double rightY = static_cast<double>(right.y) - player_.blockY;
            return leftX * leftX + leftY * leftY <
                   rightX * rightX + rightY * rightY;
        });
    constexpr std::size_t kMaximumRegionResolutions = 512;
    if (candidates.size() > kMaximumRegionResolutions) {
        logger_.warn(
            "地图缓存中的特殊地标过多，本次只精确解析距玩家最近的 512 个。");
        candidates.resize(kMaximumRegionResolutions);
    }

    // The map cache may contain previously viewed lands. Resolve every copied
    // marker through the game's own Beta coordinate-to-land routine and keep
    // only markers whose exact region equals Creature::current_region.
    const auto regionOutput = memory_.remoteMalloc(sizeof(layout::Vec2i));
    if (!regionOutput) {
        setError("无法为当前区域精确匹配分配游戏进程临时缓冲区。");
        return false;
    }
    std::size_t resolvedCount = 0;
    for (const auto& candidate : candidates) {
        constexpr layout::Vec2i sentinel{
            std::numeric_limits<std::int32_t>::max(),
            std::numeric_limits<std::int32_t>::max()};
        if (!memory_.write(*regionOutput, sentinel)) {
            continue;
        }
        const auto callResult = memory_.remoteCallFourArguments(
            pointers_.regionResolver,
            {
                pointers_.world,
                *regionOutput,
                static_cast<std::uint64_t>(
                    static_cast<std::int64_t>(candidate.x)),
                static_cast<std::uint64_t>(
                    static_cast<std::int64_t>(candidate.y))
            });
        const auto region = memory_.read<layout::Vec2i>(*regionOutput);
        if (!callResult || !region ||
            region->x == sentinel.x || region->y == sentinel.y) {
            continue;
        }
        ++resolvedCount;
        if (region->x != player_.region.x || region->y != player_.region.y) {
            continue;
        }
        const double dx = static_cast<double>(candidate.x) - player_.blockX;
        const double dy = static_cast<double>(candidate.y) - player_.blockY;
        specialLocations_.push_back({
            candidate.landmarkType,
            candidate.specialType,
            specialLocationName(candidate.specialType),
            *region,
            candidate.x,
            candidate.y,
            candidate.z,
            std::sqrt(dx * dx + dy * dy)
        });
    }
    if (!memory_.remoteFree(*regionOutput)) {
        logger_.warn("特殊物品扫描临时缓冲区释放失败；该小块将在游戏退出时回收。");
    }

    if (resolvedCount == 0) {
        setError("坐标区域解析调用没有返回有效结果；已取消显示，避免跨区域误传送。");
        return false;
    }
    std::sort(
        specialLocations_.begin(),
        specialLocations_.end(),
        [](const SpecialLocation& left, const SpecialLocation& right) {
            return left.distanceBlocks < right.distanceBlocks;
        });
    if (specialLocations_.empty()) {
        setError(
            "缓存中有其他区域的地标，但当前区域尚未缓存特殊物品；"
            "无需询问 NPC，请把地图移回玩家位置并等待当前瓦片生成。");
        return false;
    }

    lastError_.clear();
    logger_.info(
        "已从不依赖 NPC 揭示状态的 Beta 原始地标记录中，在当前精确区域匹配到 " +
        std::to_string(specialLocations_.size()) + " 个特殊物品地标。");
    return true;
}

bool TrainerEngine::teleportToSpecialLocation(std::size_t index) {
    if (index >= specialLocations_.size()) {
        setError("请选择一个有效的特殊物品地标。");
        return false;
    }
    const auto& location = specialLocations_[index];
    if (!refreshPlayer() ||
        location.region.x != player_.region.x ||
        location.region.y != player_.region.y) {
        setError("玩家已离开扫描时的区域；请重新扫描，已取消旧坐标传送。");
        return false;
    }
    // Keep a small horizontal/vertical offset so the player is not placed
    // inside the landmark mesh. The actual item remains generated by the game.
    return teleportBlocks(
        static_cast<double>(location.blockX) + 2.0,
        static_cast<double>(location.blockY) + 2.0,
        static_cast<double>(location.blockZ) + 4.0);
}

void TrainerEngine::applyCreatureFeatures() {
    const auto creatures = enumerateCreatures();
    const double radiusRaw =
        static_cast<double>(std::max(config_.auraRadiusBlocks, 0.0f)) *
        static_cast<double>(layout::kDotsPerBlock);
    const double radiusSquared = radiusRaw * radiusRaw;

    for (const auto creature : creatures) {
        if (creature == pointers_.player) {
            continue;
        }
        const auto hostility = memory_.read<std::uint8_t>(
            creature + layout::kCreatureHostility);
        const auto position = memory_.read<layout::Vec3i64>(
            creature + layout::kCreaturePosition);
        const auto health = memory_.read<float>(
            creature + layout::kCreatureHealth);
        if (!hostility || !position || !health || *health <= 0.0f) {
            continue;
        }

        if (config_.killAura && *hostility != 0) {
            const double dx = static_cast<double>(position->x - player_.rawPosition.x);
            const double dy = static_cast<double>(position->y - player_.rawPosition.y);
            const double dz = static_cast<double>(position->z - player_.rawPosition.z);
            if (dx * dx + dy * dy + dz * dz <= radiusSquared) {
                constexpr float dead = 0.0f;
                memory_.write(creature + layout::kCreatureHealth, dead);
            }
        }
        if (config_.peaceful && *hostility != 0) {
            constexpr std::uint8_t neutral = 0;
            memory_.write(creature + layout::kCreatureHostility, neutral);
        }
    }
}

bool TrainerEngine::refreshInventory() {
    inventory_.clear();
    if (!refreshPointerChain()) {
        return false;
    }
    const auto outer = memory_.read<layout::RemoteVector>(
        pointers_.player + layout::kCreatureInventoryTabs);
    if (!outer || !outer->valid(sizeof(layout::RemoteVector), 32)) {
        setError("背包外层 vector 校验失败；已停止读取，避免访问无效内存。");
        return false;
    }

    for (std::size_t tab = 0; tab < outer->size(sizeof(layout::RemoteVector)); ++tab) {
        const auto innerAddress = outer->begin + tab * sizeof(layout::RemoteVector);
        const auto inner = memory_.read<layout::RemoteVector>(innerAddress);
        if (!inner || !inner->valid(sizeof(layout::ItemStackRaw), 4096)) {
            continue;
        }
        for (std::size_t index = 0; index < inner->size(sizeof(layout::ItemStackRaw)); ++index) {
            const auto address = inner->begin + index * sizeof(layout::ItemStackRaw);
            const auto stack = memory_.read<layout::ItemStackRaw>(address);
            if (stack) {
                inventory_.push_back({tab, index, address, *stack});
            }
        }
    }
    return true;
}

bool TrainerEngine::refreshEquipment() {
    equipment_.clear();
    if (!refreshPointerChain()) {
        return false;
    }
    for (std::size_t i = 0; i < layout::kEquipmentSlotCount; ++i) {
        const auto address =
            pointers_.player + layout::kCreatureEquipment + i * sizeof(layout::ItemRaw);
        const auto item = memory_.read<layout::ItemRaw>(address);
        if (!item) {
            return false;
        }
        equipment_.push_back({i, kEquipmentNames[i], address, *item});
    }
    return true;
}

bool TrainerEngine::writeInventorySlot(
    std::size_t visibleIndex,
    const layout::ItemRaw& item,
    int quantity) {
    if (visibleIndex >= inventory_.size() || !pointers_.signatureVerified) {
        setError("请选择一个有效背包槽位。");
        return false;
    }
    const auto& slot = inventory_[visibleIndex];
    layout::ItemStackRaw replacement{std::max(quantity, 1), item};
    if (!memory_.write(slot.address, replacement)) {
        setError("写入背包槽位失败。");
        return false;
    }
    logger_.info("已覆盖背包页 " + std::to_string(slot.tab + 1) +
                 " 的槽位 " + std::to_string(slot.index + 1) + "。");
    refreshInventory();
    return true;
}

bool TrainerEngine::appendInventoryItem(
    std::size_t tab,
    const layout::ItemRaw& item,
    int quantity) {
    if (!refreshPointerChain() || !pointers_.signatureVerified) {
        return false;
    }
    const auto outer = memory_.read<layout::RemoteVector>(
        pointers_.player + layout::kCreatureInventoryTabs);
    if (!outer || !outer->valid(sizeof(layout::RemoteVector), 32) ||
        tab >= outer->size(sizeof(layout::RemoteVector))) {
        setError("目标背包分页不存在。");
        return false;
    }

    const auto innerAddress = outer->begin + tab * sizeof(layout::RemoteVector);
    const auto inner = memory_.read<layout::RemoteVector>(innerAddress);
    if (!inner || !inner->valid(sizeof(layout::ItemStackRaw), 4096)) {
        setError("背包分页 vector 校验失败。");
        return false;
    }

    layout::ItemStackRaw stack{std::max(quantity, 1), item};
    if (inner->capacity - inner->end < sizeof(layout::ItemStackRaw)) {
        const auto usedBytes = inner->end - inner->begin;
        const auto oldCount = inner->size(sizeof(layout::ItemStackRaw));
        const auto newCapacity = std::max<std::size_t>(
            4,
            std::max(oldCount + 1, oldCount * 2));
        if (newCapacity >
            std::numeric_limits<std::size_t>::max() / sizeof(layout::ItemStackRaw)) {
            setError("背包扩容尺寸溢出。");
            return false;
        }
        const auto newCapacityBytes =
            newCapacity * sizeof(layout::ItemStackRaw);
        const auto remoteBuffer = memory_.remoteMalloc(newCapacityBytes);
        if (!remoteBuffer) {
            setError("无法使用游戏自身的 UCRT 分配器扩容背包。");
            return false;
        }

        bool staged = true;
        if (usedBytes != 0) {
            std::vector<std::byte> currentItems(
                static_cast<std::size_t>(usedBytes));
            staged =
                memory_.readRaw(
                    inner->begin,
                    currentItems.data(),
                    currentItems.size()) &&
                memory_.writeRaw(
                    *remoteBuffer,
                    currentItems.data(),
                    currentItems.size());
        }
        staged =
            staged &&
            memory_.write(*remoteBuffer + usedBytes, stack);
        if (!staged) {
            memory_.remoteFree(*remoteBuffer);
            setError("背包扩容缓冲区复制失败。");
            return false;
        }

        bool committed = false;
        {
            // Prevent the render/update threads from seeing a partially
            // replaced std::vector descriptor.
            ScopedTargetThreadSuspension suspension(memory_.processId());
            const auto current = memory_.read<layout::RemoteVector>(innerAddress);
            if (current &&
                current->begin == inner->begin &&
                current->end == inner->end &&
                current->capacity == inner->capacity) {
                const layout::RemoteVector replacement{
                    *remoteBuffer,
                    *remoteBuffer + usedBytes + sizeof(layout::ItemStackRaw),
                    *remoteBuffer + newCapacityBytes
                };
                committed = memory_.write(innerAddress, replacement);
            }
        }
        if (!committed) {
            memory_.remoteFree(*remoteBuffer);
            setError("背包在扩容期间发生变化，操作已安全取消，请重试。");
            return false;
        }

        // Do not free the old vector buffer. A game thread may have cached an
        // old element pointer before suspension. The small block is reclaimed
        // automatically when the game process exits.
        logger_.info(
            "已使用游戏 UCRT 将背包分页 " + std::to_string(tab + 1) +
            " 扩容到 " + std::to_string(newCapacity) + " 个槽位。");
        refreshInventory();
        return true;
    }

    if (!memory_.write(inner->end, stack)) {
        setError("新物品数据写入失败。");
        return false;
    }
    const auto newEnd = inner->end + sizeof(layout::ItemStackRaw);
    if (!memory_.write(innerAddress + offsetof(layout::RemoteVector, end), newEnd)) {
        setError("背包 vector 尾指针更新失败。");
        return false;
    }
    logger_.info("已向背包分页 " + std::to_string(tab + 1) + " 追加物品。");
    refreshInventory();
    return true;
}

bool TrainerEngine::writeEquipmentSlot(std::size_t slot, const layout::ItemRaw& item) {
    if (slot >= layout::kEquipmentSlotCount ||
        !refreshPointerChain() ||
        !pointers_.signatureVerified) {
        setError("装备槽位无效。");
        return false;
    }
    const auto address =
        pointers_.player + layout::kCreatureEquipment + slot * sizeof(layout::ItemRaw);
    if (!memory_.write(address, item)) {
        setError("装备写入失败。");
        return false;
    }
    logger_.info("已直接写入装备槽: " + std::string(kEquipmentNames[slot]));
    refreshEquipment();
    return true;
}

void TrainerEngine::replenishAmmo() {
    if (!refreshInventory()) {
        return;
    }
    for (const auto& slot : inventory_) {
        const bool consumable = slot.stack.item.category == 1;
        const bool arrow =
            slot.stack.item.category == 3 &&
            (slot.stack.item.id == 9 || slot.stack.item.id == 14);
        if ((consumable || arrow) && slot.stack.quantity < 99) {
            constexpr std::int32_t amount = 99;
            memory_.write(slot.address, amount);
        }
    }
}

void TrainerEngine::syncEquipmentRegions() {
    if (!player_.valid) {
        return;
    }
    for (std::size_t i = 0; i < layout::kEquipmentSlotCount; ++i) {
        const auto address = pointers_.player +
                             layout::kCreatureEquipment +
                             i * sizeof(layout::ItemRaw) +
                             offsetof(layout::ItemRaw, region);
        memory_.write(address, player_.region);
    }
}

void TrainerEngine::syncSpecialItemRegions() {
    if (!player_.valid || !refreshInventory()) {
        return;
    }
    for (const auto& slot : inventory_) {
        if (slot.stack.item.category != 24) {
            continue;
        }
        const auto address =
            slot.address +
            offsetof(layout::ItemStackRaw, item) +
            offsetof(layout::ItemRaw, region);
        memory_.write(address, player_.region);
    }
}

bool TrainerEngine::setHealth(float value) {
    return refreshPointerChain() &&
           memory_.write(pointers_.player + layout::kCreatureHealth, value);
}

bool TrainerEngine::setMana(float value) {
    return refreshPointerChain() &&
           memory_.write(pointers_.player + layout::kCreatureMana, value);
}

bool TrainerEngine::setStamina(float value) {
    return refreshPointerChain() &&
           memory_.write(pointers_.player + layout::kCreatureStamina, value);
}

bool TrainerEngine::setLevel(std::uint32_t value) {
    return refreshPointerChain() &&
           memory_.write(pointers_.player + layout::kCreatureLevel, value);
}

bool TrainerEngine::setExperience(std::int32_t value) {
    return refreshPointerChain() &&
           memory_.write(pointers_.player + layout::kCreatureExperience, value);
}

bool TrainerEngine::setGold(std::int32_t value) {
    return refreshPointerChain() &&
           memory_.write(pointers_.player + layout::kCreatureGold, value);
}

bool TrainerEngine::setPlayerClass(
    std::uint8_t classType,
    std::int8_t specialization) {
    if (classType < 1 || classType > 4 ||
        specialization < 0 || specialization > 1 ||
        !refreshPointerChain() ||
        !pointers_.signatureVerified) {
        setError("职业参数无效；标准 Beta 职业 ID 为 1~4，专精为 0 或 1。");
        return false;
    }
    const std::array<std::uint8_t, 2> classData{
        classType,
        static_cast<std::uint8_t>(specialization)
    };
    if (!memory_.writeRaw(
            pointers_.player + layout::kCreatureClass,
            classData.data(),
            classData.size())) {
        setError("玩家职业写入失败。");
        return false;
    }
    logger_.info(
        "玩家职业已设为 ID " + std::to_string(classType) +
        "，专精 " + std::to_string(specialization) + "。");
    refreshPlayer();
    return true;
}

bool TrainerEngine::setPlayerRace(std::uint32_t race) {
    if (race > 255 ||
        !refreshPointerChain() ||
        !pointers_.signatureVerified) {
        setError("种族 ID 无效；安全编辑范围为 0~255。");
        return false;
    }
    if (pointers_.appearanceGenerator == 0) {
        setError("Beta 外观生成器没有通过 AOB 与 RVA 双重校验，已禁止种族写入。");
        return false;
    }

    const auto raceAddress = pointers_.player + layout::kCreatureRace;
    const auto appearanceAddress =
        pointers_.player + layout::kCreatureAppearance;
    const auto originalRace = memory_.read<std::uint32_t>(raceAddress);
    const auto originalAppearance =
        memory_.read<layout::AppearanceRaw>(appearanceAddress);
    if (!originalRace || !originalAppearance ||
        !plausibleAppearance(*originalAppearance)) {
        setError("写入前无法读取玩家种族或 Beta Appearance 数据。");
        return false;
    }
    if (!memory_.write(raceAddress, race)) {
        setError("玩家种族写入失败。");
        return false;
    }

    // Merely changing Creature::race leaves the old mesh in Appearance. Call
    // the exact Beta generator verified at RVA 0x53E80 so body, head, hair and
    // race-owned attachments are rebuilt together.
    const auto generated = memory_.remoteCallFourArguments(
        pointers_.appearanceGenerator,
        {raceAddress, appearanceAddress, 0, 0});
    const auto raceReadback = memory_.read<std::uint32_t>(raceAddress);
    const auto appearanceReadback =
        memory_.read<layout::AppearanceRaw>(appearanceAddress);
    const bool appearanceChanged =
        appearanceReadback &&
        std::memcmp(
            &*originalAppearance,
            &*appearanceReadback,
            sizeof(layout::AppearanceRaw)) != 0;
    if (!generated ||
        !raceReadback || *raceReadback != race ||
        !appearanceReadback || !plausibleAppearance(*appearanceReadback) ||
        (race != *originalRace && !appearanceChanged)) {
        memory_.write(raceAddress, *originalRace);
        memory_.write(appearanceAddress, *originalAppearance);
        setError("种族外观重建没有通过回读校验，原种族与外观已回滚。");
        refreshPlayer();
        return false;
    }

    lastError_.clear();
    logger_.info(
        "玩家种族已设为 ID " + std::to_string(race) +
        "，Beta 外观模型已由游戏生成器重建。");
    if (!refreshPlayer()) {
        setError("种族已写入，但刷新玩家快照失败，请手动重扫。");
        return false;
    }
    return true;
}

bool TrainerEngine::readPlayerAppearance(layout::AppearanceRaw& output) {
    if (!refreshPointerChain()) {
        return false;
    }
    const auto appearance = memory_.read<layout::AppearanceRaw>(
        pointers_.player + layout::kCreatureAppearance);
    if (!appearance || !plausibleAppearance(*appearance)) {
        setError("玩家 Appearance 数据校验失败。");
        return false;
    }
    output = *appearance;
    return true;
}

bool TrainerEngine::writePlayerAppearance(const layout::AppearanceRaw& value) {
    if (!plausibleAppearance(value) ||
        !refreshPointerChain() ||
        !pointers_.signatureVerified) {
        setError("外观数据包含无效数值，已取消写入。");
        return false;
    }
    const auto current = memory_.read<layout::AppearanceRaw>(
        pointers_.player + layout::kCreatureAppearance);
    if (!current || !plausibleAppearance(*current)) {
        setError("写入前无法读取当前玩家 Appearance。");
        return false;
    }

    const auto appearanceAddress =
        pointers_.player + layout::kCreatureAppearance;
    const auto writeEditableFields =
        [&](const layout::AppearanceRaw& appearance) {
            // Do not overwrite movement flags, body/hitbox scales or animation
            // rotations: the game updates those fields while the player moves.
            const bool modelsWritten = memory_.writeRaw(
                appearanceAddress + offsetof(layout::AppearanceRaw, headModel),
                &appearance.headModel,
                sizeof(appearance.headModel) * 8);
            const bool primaryScalesWritten = memory_.writeRaw(
                appearanceAddress + offsetof(layout::AppearanceRaw, headScale),
                &appearance.headScale,
                sizeof(float) * 4);
            const bool tailScaleWritten = memory_.write(
                appearanceAddress + offsetof(layout::AppearanceRaw, tailScale),
                appearance.tailScale);
            const bool shoulderScaleWritten = memory_.write(
                appearanceAddress + offsetof(layout::AppearanceRaw, shoulderScale),
                appearance.shoulderScale);
            const bool wingsScaleWritten = memory_.write(
                appearanceAddress + offsetof(layout::AppearanceRaw, wingsScale),
                appearance.wingsScale);
            const bool positionsWritten = memory_.writeRaw(
                appearanceAddress + offsetof(layout::AppearanceRaw, chestPosition),
                &appearance.chestPosition,
                sizeof(layout::Vec3f) * 6);
            return modelsWritten &&
                   primaryScalesWritten &&
                   tailScaleWritten &&
                   shoulderScaleWritten &&
                   wingsScaleWritten &&
                   positionsWritten;
        };

    bool written = false;
    {
        ScopedTargetThreadSuspension suspension(memory_.processId());
        written = writeEditableFields(value);
        if (!written) {
            writeEditableFields(*current);
        }
    }
    if (!written) {
        setError("玩家 Appearance 写入失败。");
        return false;
    }
    logger_.debug("玩家外观已更新。");
    return true;
}

bool TrainerEngine::setWorldTime(float milliseconds) {
    if (!refreshPointerChain()) {
        return false;
    }
    const float wrapped = wrapTime(milliseconds);
    // The embedded host world is authoritative in single-player. Writing only
    // Game::world lets the next host tick overwrite it, which produces flicker.
    const auto hostWorldTime =
        pointers_.game + layout::kGameHost + layout::kHostWorld + layout::kWorldTime;
    const bool hostWritten = memory_.write(hostWorldTime, wrapped);
    const bool clientWritten =
        memory_.write(pointers_.world + layout::kWorldTime, wrapped);
    if (!hostWritten || !clientWritten) {
        setError("世界时间写入失败。");
        return false;
    }
    return true;
}

bool TrainerEngine::teleportBlocks(double x, double y, double z) {
    if (!refreshPointerChain()) {
        return false;
    }
    constexpr double maxCoordinate =
        static_cast<double>(std::numeric_limits<std::int64_t>::max()) /
        static_cast<double>(layout::kDotsPerBlock);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        std::abs(x) > maxCoordinate ||
        std::abs(y) > maxCoordinate ||
        std::abs(z) > maxCoordinate) {
        setError("传送坐标超出有效范围。");
        return false;
    }
    layout::Vec3i64 raw{
        static_cast<std::int64_t>(std::llround(x * layout::kDotsPerBlock)),
        static_cast<std::int64_t>(std::llround(y * layout::kDotsPerBlock)),
        static_cast<std::int64_t>(std::llround(z * layout::kDotsPerBlock))
    };
    if (!memory_.write(pointers_.player + layout::kCreaturePosition, raw)) {
        setError("传送写入失败。");
        return false;
    }
    logger_.info("玩家坐标已更新。");
    refreshPlayer();
    return true;
}

bool TrainerEngine::nudgeBlocks(double dx, double dy, double dz) {
    if (!refreshPlayer()) {
        return false;
    }
    return teleportBlocks(
        player_.blockX + dx,
        player_.blockY + dy,
        player_.blockZ + dz);
}

void TrainerEngine::saveCurrentPosition() {
    if (!refreshPlayer()) {
        return;
    }
    config_.savedX = player_.blockX;
    config_.savedY = player_.blockY;
    config_.savedZ = player_.blockZ;
    logger_.info("已记录当前位置为传送点。");
}

bool TrainerEngine::teleportSavedPosition() {
    return teleportBlocks(config_.savedX, config_.savedY, config_.savedZ);
}

bool TrainerEngine::applyEquipAnything(bool enabled) {
    if (!patches_.setEnabled("equip_anything", enabled)) {
        config_.equipAnythingPatch = patches_.enabled("equip_anything");
        return false;
    }
    config_.equipAnythingPatch = enabled;
    return true;
}

bool TrainerEngine::applyRegionSpawnPatch(bool enabled) {
    if (!patches_.setEnabled("unrestricted_region_spawns", enabled)) {
        config_.regionSpawnPatch = patches_.enabled("unrestricted_region_spawns");
        return false;
    }
    config_.regionSpawnPatch = enabled;
    return true;
}

bool TrainerEngine::applyNoRSkillCooldown(bool enabled) {
    if (!patches_.setEnabled("no_r_skill_cooldown", enabled)) {
        config_.noRSkillCooldownPatch =
            patches_.enabled("no_r_skill_cooldown");
        return false;
    }
    config_.noRSkillCooldownPatch = enabled;
    return true;
}

bool TrainerEngine::applyFreeCrafting(bool enabled) {
    constexpr const char* kCheckPatch = "craft_without_material_check";
    constexpr const char* kConsumptionPatch =
        "craft_without_material_consumption";

    if (enabled) {
        if (!patches_.setEnabled(kCheckPatch, true)) {
            config_.freeCraftingPatch =
                patches_.enabled(kCheckPatch) &&
                patches_.enabled(kConsumptionPatch);
            return false;
        }
        if (!patches_.setEnabled(kConsumptionPatch, true)) {
            patches_.setEnabled(kCheckPatch, false);
            config_.freeCraftingPatch = false;
            setError(
                "制作材料扣除补丁未能安全启用；材料检查补丁已回滚。");
            return false;
        }
    } else {
        if (!patches_.setEnabled(kConsumptionPatch, false)) {
            config_.freeCraftingPatch =
                patches_.enabled(kCheckPatch) &&
                patches_.enabled(kConsumptionPatch);
            return false;
        }
        if (!patches_.setEnabled(kCheckPatch, false)) {
            // Keep the pair in its previous all-enabled state if the second
            // restore unexpectedly fails, rather than leave a half patch.
            patches_.setEnabled(kConsumptionPatch, true);
            config_.freeCraftingPatch =
                patches_.enabled(kCheckPatch) &&
                patches_.enabled(kConsumptionPatch);
            setError(
                "制作材料检查补丁未能安全还原；已尝试恢复到完整启用状态。");
            return false;
        }
    }
    config_.freeCraftingPatch = enabled;
    return true;
}

void TrainerEngine::applyConfiguredPatches() {
    if (!memory_.attached()) {
        return;
    }
    const bool equipAnything = config_.equipAnythingPatch;
    const bool regionSpawns = config_.regionSpawnPatch;
    const bool noRSkillCooldown = config_.noRSkillCooldownPatch;
    const bool freeCrafting = config_.freeCraftingPatch;
    applyEquipAnything(equipAnything);
    applyRegionSpawnPatch(regionSpawns);
    applyNoRSkillCooldown(noRSkillCooldown);
    applyFreeCrafting(freeCrafting);
}

bool TrainerEngine::saveConfig() {
    std::string error;
    if (!config_.save(configFile(), error)) {
        setError("保存配置失败: " + error);
        return false;
    }
    logger_.info("配置已保存。");
    return true;
}

bool TrainerEngine::loadConfig() {
    std::string error;
    if (!config_.load(configFile(), error)) {
        setError("加载配置失败: " + error);
        return false;
    }
    logger_.info("配置已加载。");
    if (memory_.attached()) {
        applyConfiguredPatches();
    }
    return true;
}

bool TrainerEngine::rebuildItemDatabase() {
    return items_.rebuild(
        std::filesystem::path(widen(config_.gameDirectory)),
        cacheFile());
}

bool TrainerEngine::launchGame() {
    const auto directory = std::filesystem::path(widen(config_.gameDirectory));
    auto executable = directory / "cubeworld_cn_V1.4.exe";
    if (!std::filesystem::exists(executable)) {
        executable = directory / "cubeworld.exe";
    }
    if (!std::filesystem::exists(executable)) {
        setError("游戏可执行文件不存在，请检查游戏目录。");
        return false;
    }
    const auto result = reinterpret_cast<std::intptr_t>(ShellExecuteW(
        nullptr,
        L"open",
        executable.c_str(),
        nullptr,
        directory.c_str(),
        SW_SHOWNORMAL));
    if (result <= 32) {
        setError("启动游戏失败，ShellExecute 错误码: " + std::to_string(result));
        return false;
    }
    logger_.info("已启动 Cube World。");
    return true;
}

bool TrainerEngine::hotkeyPressed(int virtualKey) {
    if (virtualKey <= 0 || virtualKey > 0xFF) {
        return false;
    }
    const bool down = (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
    const bool previous = hotkeyState_[virtualKey];
    hotkeyState_[virtualKey] = down;
    return down && !previous;
}

void TrainerEngine::setHotkeyCaptureActive(bool active) {
    if (hotkeyCaptureActive_ == active) {
        return;
    }
    hotkeyCaptureActive_ = active;
    hotkeyState_.clear();
    if (!active) {
        const std::array<int, 9> bindings{
            config_.hotkeys.attach,
            config_.hotkeys.godMode,
            config_.hotkeys.infiniteStamina,
            config_.hotkeys.noRSkillCooldown,
            config_.hotkeys.freeCrafting,
            config_.hotkeys.freezeTime,
            config_.hotkeys.peaceful,
            config_.hotkeys.killAura,
            config_.hotkeys.teleportSaved
        };
        for (const int key : bindings) {
            if (key > 0 && key <= 0xFF) {
                hotkeyState_[key] = (GetAsyncKeyState(key) & 0x8000) != 0;
            }
        }
    }
}

void TrainerEngine::processHotkeys() {
    if (hotkeyCaptureActive_) {
        return;
    }
    if (hotkeyPressed(config_.hotkeys.attach)) {
        if (attached()) {
            detach();
        } else {
            attach();
        }
    }
    if (hotkeyPressed(config_.hotkeys.godMode)) {
        config_.godMode = !config_.godMode;
    }
    if (hotkeyPressed(config_.hotkeys.infiniteStamina)) {
        config_.infiniteStamina = !config_.infiniteStamina;
    }
    if (hotkeyPressed(config_.hotkeys.noRSkillCooldown)) {
        applyNoRSkillCooldown(!config_.noRSkillCooldownPatch);
    }
    if (hotkeyPressed(config_.hotkeys.freeCrafting)) {
        applyFreeCrafting(!config_.freeCraftingPatch);
    }
    if (hotkeyPressed(config_.hotkeys.freezeTime)) {
        config_.freezeTime = !config_.freezeTime;
    }
    if (hotkeyPressed(config_.hotkeys.peaceful)) {
        config_.peaceful = !config_.peaceful;
    }
    if (hotkeyPressed(config_.hotkeys.killAura)) {
        config_.killAura = !config_.killAura;
    }
    if (hotkeyPressed(config_.hotkeys.teleportSaved)) {
        teleportSavedPosition();
    }
}

void TrainerEngine::setError(std::string error) {
    lastError_ = std::move(error);
    logger_.error(lastError_);
}

} // namespace cw
