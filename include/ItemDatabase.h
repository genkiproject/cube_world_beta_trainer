#pragma once

#include "GameLayout.h"
#include "Logger.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace cw {

enum class ItemGroup {
    All,
    Consumable,
    Weapon,
    Armor,
    Material,
    Pet,
    Quest,
    Artifact,
    Special,
    Other,
    EntityName
};

struct ItemRecord {
    std::string nameZh;
    std::string nameEn;
    ItemGroup group{ItemGroup::Other};
    int category{};
    int id{};
    int material{};
    int rarity{};
    bool spawnable{true};
    std::string note;
};

class ItemDatabase {
public:
    explicit ItemDatabase(Logger& logger) : logger_(logger) {}

    bool initialize(
        const std::filesystem::path& gameDirectory,
        const std::filesystem::path& cacheFile);
    bool rebuild(
        const std::filesystem::path& gameDirectory,
        const std::filesystem::path& cacheFile);

    [[nodiscard]] const std::vector<ItemRecord>& records() const { return records_; }
    [[nodiscard]] std::vector<std::size_t> search(
        std::string_view text,
        ItemGroup group) const;
    [[nodiscard]] layout::ItemRaw makeItem(
        const ItemRecord& record,
        layout::Vec2i region,
        int quantityRarity,
        std::uint32_t modifier,
        int materialOverride) const;

    static const char* groupName(ItemGroup group);
    static const char* groupIcon(ItemGroup group);

private:
    void buildKnownItems();
    void scanLocalizedNames(const std::filesystem::path& dictionary);
    bool loadCache(const std::filesystem::path& file);
    bool saveCache(const std::filesystem::path& file) const;
    void add(ItemRecord record);

    Logger& logger_;
    std::vector<ItemRecord> records_;
};

} // namespace cw
