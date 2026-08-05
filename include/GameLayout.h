#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cw::layout {

inline constexpr std::uint64_t kExpectedGamePointerRva = 0x551A80;

inline constexpr std::uint64_t kGameWorld = 0x008;
inline constexpr std::uint64_t kGameWorldMap = 0x010;
// In the 2019 Beta build the authoritative single-player world is embedded in
// Game::host. Host has an 8-byte vtable before its World member.
inline constexpr std::uint64_t kGameHost = 0x6E8;
inline constexpr std::uint64_t kHostWorld = 0x008;
inline constexpr std::uint64_t kWorldDay = 0x008;
inline constexpr std::uint64_t kWorldTime = 0x00C;
inline constexpr std::uint64_t kWorldCreatures = 0x040;
inline constexpr std::uint64_t kWorldLocalCreature = 0x448;

// WorldMap owns an MSVC std::map cache at +0x188. Each cached map tile has
// three std::list members; the second list contains map landmarks, including
// the special-item icons rendered by the 2019 Beta map.
inline constexpr std::uint64_t kWorldMapTileCache = 0x188;
inline constexpr std::uint64_t kMapTileSpecialLocations = 0x038;
inline constexpr std::uint64_t kMapTreeNodeKey = 0x020;
inline constexpr std::uint64_t kMapTreeNodeValue = 0x030;
// std::list node payload begins at +0x10. The first dword is the base
// landmark icon; +0x20 is a separate overlay icon used for regional special
// items. Treating +0x20 as the base type caused valid icons to be mislabeled.
inline constexpr std::uint64_t kMapLocationLandmarkType = 0x010;
inline constexpr std::uint64_t kMapLocationX = 0x014;
inline constexpr std::uint64_t kMapLocationY = 0x018;
inline constexpr std::uint64_t kMapLocationZ = 0x01C;
inline constexpr std::uint64_t kMapLocationSpecialType = 0x020;

inline constexpr std::uint64_t kExpectedAppearanceGeneratorRva = 0x053E80;
inline constexpr std::uint64_t kExpectedRegionResolverRva = 0x2ADA20;

inline constexpr std::uint64_t kCreaturePosition = 0x010;
inline constexpr std::uint64_t kCreatureHostility = 0x060;
inline constexpr std::uint64_t kCreatureRace = 0x064;
inline constexpr std::uint64_t kCreatureAppearance = 0x078;
inline constexpr std::uint64_t kCreatureLevel = 0x144;
inline constexpr std::uint64_t kCreatureExperience = 0x148;
inline constexpr std::uint64_t kCreatureClass = 0x14C;
inline constexpr std::uint64_t kCreatureSpecialization = 0x14D;
inline constexpr std::uint64_t kCreatureRegion = 0x150;
inline constexpr std::uint64_t kCreatureHealth = 0x180;
inline constexpr std::uint64_t kCreatureBlockPower = 0x184;
inline constexpr std::uint64_t kCreatureMana = 0x188;
inline constexpr std::uint64_t kCreatureEquipment = 0x278;
inline constexpr std::uint64_t kCreatureName = 0x958;
inline constexpr std::uint64_t kCreatureStamina = 0x9A0;
inline constexpr std::uint64_t kCreatureInventoryTabs = 0x9F0;
inline constexpr std::uint64_t kCreatureGold = 0xAAC;

inline constexpr std::int64_t kDotsPerBlock = 65536;
inline constexpr std::size_t kEquipmentSlotCount = 11;

struct Vec2i {
    std::int32_t x{};
    std::int32_t y{};
};

struct Vec3i64 {
    std::int64_t x{};
    std::int64_t y{};
    std::int64_t z{};
};

struct Vec3f {
    float x{};
    float y{};
    float z{};
};

struct RemoteVector {
    std::uint64_t begin{};
    std::uint64_t end{};
    std::uint64_t capacity{};

    [[nodiscard]] bool valid(std::size_t elementSize, std::size_t maxCount) const {
        if (elementSize == 0 || begin == 0 || end < begin || capacity < end) {
            return false;
        }
        const auto used = end - begin;
        const auto reserved = capacity - begin;
        return used % elementSize == 0 &&
               reserved % elementSize == 0 &&
               used / elementSize <= maxCount;
    }

    [[nodiscard]] std::size_t size(std::size_t elementSize) const {
        return elementSize == 0 ? 0 : static_cast<std::size_t>((end - begin) / elementSize);
    }
};

struct RemoteList {
    std::uint64_t head{};
    std::uint64_t size{};
};

struct RemoteTree {
    std::uint64_t head{};
    std::uint64_t size{};
};

#pragma pack(push, 1)
// Cube World Beta/Steam 2019 EntityData::Appearance. This is the 0xB0-byte
// Release layout, not the differently arranged Alpha creature data.
struct AppearanceRaw {
    std::int16_t field78{};
    std::array<std::uint8_t, 4> hairColor{};
    std::array<std::byte, 2> padding06{};
    std::uint32_t movementFlags{};
    float graphicsScale{};
    float hitboxScale{};
    float physicsScale{};
    std::int16_t headModel{};
    std::int16_t hairModel{};
    std::int16_t handsModel{};
    std::int16_t feetModel{};
    std::int16_t chestModel{};
    std::int16_t tailModel{};
    std::int16_t shoulderModel{};
    std::int16_t wingsModel{};
    float headScale{};
    float chestScale{};
    float handsScale{};
    float feetScale{};
    float unknownScale{};
    float weaponScale{};
    float tailScale{};
    float shoulderScale{};
    float wingsScale{};
    std::int32_t chestRotationBits{};
    Vec3f handsRotation{};
    Vec3f wingsRotation{};
    Vec3f chestPosition{};
    Vec3f headPosition{};
    Vec3f handsPosition{};
    Vec3f feetPosition{};
    Vec3f unknownPosition{};
    Vec3f wingsPosition{};
};

struct SpiritRaw {
    std::uint8_t material{};
    std::int8_t x{};
    std::int8_t y{};
    std::int8_t z{};
};

struct ItemRaw {
    std::int8_t category{};
    std::array<std::byte, 3> padding03{};
    std::int32_t id{};
    std::uint32_t modifier{};
    Vec2i region{};
    std::int8_t rarity{};
    std::array<std::byte, 3> padding15{};
    std::int32_t formulaCategory{};
    std::int8_t material{};
    std::array<SpiritRaw, 32> spirits{};
    std::uint8_t spiritCount{};
    std::array<std::byte, 2> padding9E{};
};

struct ItemStackRaw {
    std::int32_t quantity{};
    ItemRaw item{};
};
#pragma pack(pop)

static_assert(sizeof(SpiritRaw) == 0x4);
static_assert(sizeof(ItemRaw) == 0xA0);
static_assert(sizeof(ItemStackRaw) == 0xA4);
static_assert(sizeof(RemoteVector) == 0x18);
static_assert(sizeof(RemoteList) == 0x10);
static_assert(sizeof(RemoteTree) == 0x10);
static_assert(sizeof(AppearanceRaw) == 0xB0);
static_assert(offsetof(AppearanceRaw, headModel) == 0x18);
static_assert(offsetof(AppearanceRaw, chestPosition) == 0x68);
static_assert(offsetof(AppearanceRaw, wingsPosition) == 0xA4);

} // namespace cw::layout
