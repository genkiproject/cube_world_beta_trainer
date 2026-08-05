#include "ItemDatabase.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <regex>
#include <sstream>
#include <unordered_set>

namespace cw {
namespace {

using nlohmann::json;

struct NamedId {
    int id;
    const char* zh;
    const char* en;
};

std::string lowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool containsInsensitive(const std::string& value, const std::string& query) {
    if (query.empty()) {
        return true;
    }
    return lowerAscii(value).find(lowerAscii(query)) != std::string::npos;
}

std::string cleanTranslation(std::string value) {
    value = std::regex_replace(value, std::regex(R"(\{[^{}]*#plural\s*)"), "");
    const auto pipe = value.find('|');
    if (pipe != std::string::npos) {
        value.erase(pipe);
    }
    constexpr std::string_view nonBreakingSpace = "\xC2\xA0";
    for (std::size_t position = value.find(nonBreakingSpace);
         position != std::string::npos;
         position = value.find(nonBreakingSpace, position + 1)) {
        value.replace(position, nonBreakingSpace.size(), " ");
    }
    value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) {
        return c == '\r' || c == '\n' || c == '\t';
    }), value.end());
    while (!value.empty() && value.front() == ' ') {
        value.erase(value.begin());
    }
    while (!value.empty() &&
           (value.back() == ' ' || value.back() == '}')) {
        value.pop_back();
    }
    return value;
}

} // namespace

const char* ItemDatabase::groupName(ItemGroup group) {
    switch (group) {
    case ItemGroup::All: return "全部";
    case ItemGroup::Consumable: return "消耗品";
    case ItemGroup::Weapon: return "武器";
    case ItemGroup::Armor: return "防具";
    case ItemGroup::Material: return "材料";
    case ItemGroup::Pet: return "宠物";
    case ItemGroup::Quest: return "任务物品";
    case ItemGroup::Artifact: return "神器";
    case ItemGroup::Special: return "特殊物品";
    case ItemGroup::Other: return "其他";
    case ItemGroup::EntityName: return "NPC/怪物名称";
    }
    return "未知";
}

const char* ItemDatabase::groupIcon(ItemGroup group) {
    switch (group) {
    case ItemGroup::Consumable: return "[药]";
    case ItemGroup::Weapon: return "[武]";
    case ItemGroup::Armor: return "[甲]";
    case ItemGroup::Material: return "[材]";
    case ItemGroup::Pet: return "[宠]";
    case ItemGroup::Quest: return "[任]";
    case ItemGroup::Artifact: return "[神]";
    case ItemGroup::Special: return "[特]";
    case ItemGroup::EntityName: return "[生]";
    default: return "[物]";
    }
}

void ItemDatabase::add(ItemRecord record) {
    records_.push_back(std::move(record));
}

void ItemDatabase::buildKnownItems() {
    static constexpr NamedId consumables[] = {
        {0, "曲奇", "Cookie"}, {1, "生命药水", "Life Potion"},
        {2, "仙人掌药水", "Cactus Potion"}, {3, "智慧精华", "Essence of Wisdom"},
        {4, "人参汤", "Ginseng Soup"}, {5, "大型蘑菇药", "Large Mushroom"},
        {6, "大型蘑菇药（变体）", "Large Mushroom Variant"}, {7, "雪莓糊", "Snowberry Mash"},
        {8, "蘑菇串", "Mushroom Spit"}, {9, "炸弹", "Bomb"},
        {10, "菠萝片", "Pineapple Slice"}, {11, "南瓜松饼", "Pumpkin Muffin"},
        {12, "强效生命药水", "Greater Life Potion"}, {13, "传送石", "Portal Stone"},
        {14, "苹果", "Apple"}
    };
    for (const auto& item : consumables) {
        add({item.zh, item.en, ItemGroup::Consumable, 1, item.id, 0, 0, true, ""});
    }

    static constexpr NamedId weapons[] = {
        {0, "剑", "Sword"}, {1, "斧", "Axe"}, {2, "锤", "Mace"},
        {3, "匕首", "Dagger"}, {4, "拳套", "Fist"}, {5, "长剑", "Longsword"},
        {6, "弓", "Bow"}, {7, "弩", "Crossbow"}, {8, "回旋镖", "Boomerang"},
        {9, "箭矢", "Arrow"}, {10, "法杖", "Staff"}, {11, "魔杖", "Wand"},
        {12, "手镯", "Bracelet"}, {13, "盾牌", "Shield"}, {14, "箭袋", "Quiver"},
        {15, "巨剑", "Greatsword"}, {16, "巨斧", "Greataxe"}, {17, "巨锤", "Greatmace"},
        {18, "叉形工具（NPC）", "Fork Tool"}, {19, "镐（NPC）", "Pickaxe"},
        {20, "火把", "Torch"}, {21, "放大镜", "Magnifying Glass"}
    };
    for (const auto& item : weapons) {
        add({item.zh, item.en, ItemGroup::Weapon, 3, item.id, 1, 0, true,
             item.id >= 18 ? "未完成/NPC 物品，使用前建议预览并备份存档。" : ""});
    }

    static constexpr NamedId armor[] = {
        {4, "胸甲", "Chest Armor"}, {5, "手套", "Gloves"}, {6, "靴子", "Boots"},
        {7, "肩甲", "Shoulder Armor"}, {8, "护符", "Amulet"}, {9, "戒指", "Ring"}
    };
    for (const auto& item : armor) {
        add({item.zh, item.en, ItemGroup::Armor, item.id, 0, 1, 0, true, ""});
    }

    static constexpr NamedId materials[] = {
        {0, "金属块", "Nugget"}, {1, "原木", "Log"}, {2, "羽毛", "Feather"},
        {3, "角", "Horn"}, {4, "爪", "Claw"}, {5, "纤维", "Fiber"},
        {6, "蛛网", "Cobweb"}, {7, "毛发", "Hair"}, {8, "水晶", "Crystal"},
        {9, "纱线", "Yarn"}, {10, "方块", "Cube"}, {11, "胶囊", "Capsule"},
        {12, "烧瓶", "Flask"}, {13, "宝珠", "Orb"}, {14, "精灵方块", "Spirit Cube"},
        {15, "蘑菇", "Mushroom"}, {16, "南瓜", "Pumpkin"}, {17, "菠萝", "Pineapple"},
        {18, "萝卜片", "Radish Slice"}, {19, "微光蘑菇", "Shimmer Mushroom"},
        {20, "人参根", "Ginseng Root"}, {21, "洋葱片", "Onion Slice"},
        {22, "心之花", "Heartflower"}, {23, "仙人掌果", "Prickly Pear"},
        {24, "冰之花", "Iceflower"}, {25, "灵魂花", "Soulflower"},
        {26, "水瓶", "Water Flask"}, {27, "雪莓", "Snowberry"},
        {28, "心智花", "Mindflower"}, {29, "法力兰", "Mana Orchid"},
        {30, "精灵花", "Spirit Flower"}, {31, "卷心菜", "Cabbage"},
        {32, "绿宝石", "Emerald"}, {33, "蓝宝石", "Sapphire"},
        {34, "红宝石", "Ruby"}, {35, "钻石", "Diamond"},
        {36, "龙根", "Dragon Root"}, {37, "露珠", "Dew Drop"},
        {38, "糖块", "Sugar Cube"}, {39, "冰块", "Ice Cube"},
        {40, "柠檬", "Lemon"}, {41, "香蕉", "Banana"},
        {42, "羽衣甘蓝", "Kale"}, {43, "可可豆", "Cocoa Bean"}
    };
    for (const auto& item : materials) {
        add({item.zh, item.en, ItemGroup::Material, 11, item.id, 0, 0, true, ""});
    }

    static constexpr NamedId pets[] = {
        {75, "鳄鱼", "Crocodile"}, {170, "野猪", "Boar"}, {50, "猴子", "Monkey"},
        {151, "大黄蜂", "Bumblebee"}, {36, "豪猪", "Porcupine"}, {62, "蚊子", "Mosquito"},
        {156, "海狸", "Beaver"}, {19, "柯利犬", "Collie"}, {40, "蓝色史莱姆", "Blue Slime"},
        {102, "树皮甲虫", "Bark Beetle"}, {295, "蜗牛", "Snail"}, {98, "马", "Horse"},
        {30, "黑猫", "Black Cat"}, {66, "沙漠奔跑者", "Desert Runner"}, {35, "兔子", "Bunny"},
        {56, "鸡", "Chicken"}, {25, "乌龟", "Turtle"}, {91, "浣熊", "Raccoon"},
        {67, "孔雀", "Peacock"}, {23, "棕色羊驼", "Brown Alpaca"}, {87, "鼹鼠", "Mole"},
        {201, "猛犸幼崽", "Baby Mammoth"}, {34, "绵羊", "Sheep"}, {27, "苏格兰梗", "Scottish Terrier"},
        {103, "火焰甲虫", "Fire Beetle"}, {99, "骆驼", "Camel"}, {89, "考拉", "Koala"},
        {60, "苍蝇", "Fly"}, {58, "鹦鹉", "Parrot"}, {37, "绿色史莱姆", "Green Slime"},
        {105, "柠檬甲虫", "Lemon Beetle"}, {55, "乌鸦", "Crow"}, {92, "猫头鹰", "Owl"},
        {104, "长鼻甲虫", "Snout Beetle"}, {59, "蝙蝠", "Bat"}, {61, "蠓", "Midge"},
        {192, "萝卜幼苗", "Radishling Sprout"}, {64, "叶之奔跑者", "Leaf Runner"},
        {293, "毛毛虫", "Caterpillar"}, {88, "咬咬怪", "Biter"}, {200, "大象幼崽", "Baby Elephant"},
        {38, "粉色史莱姆", "Pink Slime"}, {53, "黄蜂", "Hornet"}, {33, "猪", "Pig"},
        {294, "土毛虫", "Earth Caterpillar"}, {210, "火烈鸟", "Flamingo"},
        {63, "平原奔跑者", "Plain Runner"}, {57, "海鸥", "Seagull"}, {93, "企鹅", "Penguin"},
        {193, "科姆林幼苗", "Cormling Sprout"}, {90, "松鼠", "Squirrel"}, {106, "螃蟹", "Crab"},
        {74, "鸭嘴兽", "Duckbill"}, {22, "浅色羊驼", "Light Alpaca"}, {26, "梗犬", "Terrier"},
        {86, "喷吐怪", "Spitter"}, {65, "雪地奔跑者", "Snow Runner"}, {39, "黄色史莱姆", "Yellow Slime"}
    };
    for (const auto& item : pets) {
        add({item.zh, item.en, ItemGroup::Pet, 20, item.id, 0, 4, true,
             "宠物笼；部分 Beta 版本中的可用性可能不同。"});
        add({std::string(item.zh) + "喜爱的食物", std::string(item.en) + " Pet Food",
             ItemGroup::Pet, 21, item.id, 0, 0, true, "宠物食物的子类型与宠物 ID 相同。"});
    }

    static constexpr NamedId questItems[] = {
        {0, "金钥匙", "Gold Key"}, {1, "骨钥匙", "Bone Key"}, {2, "青铜钥匙", "Bronze Key"},
        {3, "银钥匙", "Silver Key"}, {4, "骷髅钥匙", "Skull Key"}, {5, "铁钥匙", "Iron Key"},
        {6, "生锈钥匙", "Rusty Key"}, {7, "划痕钥匙", "Scratched Key"},
        {8, "华丽钥匙", "Adorned Key"}, {9, "铜钥匙", "Copper Key"},
        {10, "黑曜石钥匙", "Obsidian Key"}, {11, "钢钥匙", "Steel Key"},
        {12, "扭曲钥匙", "Twisted Key"}, {13, "小钥匙", "Small Key"},
        {14, "沉重钥匙", "Heavy Key"}, {15, "巨型钥匙", "Massive Key"},
        {16, "木钥匙", "Wood Key"}, {17, "石钥匙", "Stone Key"},
        {18, "微型钥匙", "Tiny Key"}, {19, "精致钥匙", "Delicate Key"},
        {20, "任务护符", "Quest Amulet"}, {21, "任务护符（变体）", "Quest Amulet Variant"},
        {22, "珠宝盒", "Jewel Case"}, {23, "达里克宝藏", "Treasure of Daric"},
        {24, "达里克雕像", "Daric Statue"}, {25, "达里克宝石", "Jewel of Daric"},
        {26, "达里克盒", "Daric Case"}, {27, "达里克药草", "Daric Herb"},
        {28, "达里克之花", "Daric Flower"}, {29, "信件", "Letter"},
        {30, "龙涎", "Dragon Drool"}, {31, "青蛙黏液", "Frog Slime"},
        {32, "石像鬼牙齿", "Gargoyle Tooth"}, {33, "黏滑眼球", "Slimy Eye"},
        {34, "扫帚", "Broom"}, {35, "锚", "Anchor"}, {36, "手杖", "Walking Stick"},
        {37, "巨魔指甲", "Troll Fingernail"}, {38, "勺子", "Spoon"},
        {39, "袜子", "Pair of Socks"}, {40, "野餐篮", "Picnic Basket"},
        {41, "平底锅", "Pan"}, {42, "午餐盒", "Lunch Box"}, {43, "幸运符", "Lucky Charm"},
        {44, "腰带", "Belt"}, {45, "稀有达里克水晶", "Rare Daric Crystal"},
        {46, "达里克布料碎片", "Daric Fabric Scrap"}, {47, "纽扣", "Button"},
        {48, "达里克水果", "Daric Fruit"}, {49, "达里克坚果", "Daric Nut"},
        {50, "稀有达里克纤维", "Rare Daric Fiber"}, {51, "稀有达里克花朵", "Rare Daric Blossom"},
        {52, "魔法书", "Magic Book"}, {53, "法术书", "Spellbook"},
        {54, "魔法锁住的书", "Magically Locked Book"}, {55, "破损武器", "Broken Weapon"},
        {56, "魔化达里克木材", "Enchanted Daric Timber"}, {57, "幽灵残骸", "Ghost Remains"},
        {58, "药膏", "Salve"}, {59, "解毒剂", "Antivenom"}, {60, "止痛药", "Painkiller"},
        {61, "耐力药水", "Stamina Potion"}, {62, "药品", "Medicine"},
        {63, "任务剑", "Quest Sword"}, {64, "任务胸甲", "Quest Chest Armor"},
        {65, "任务护符（装备）", "Quest Amulet Equipment"}, {66, "任务戒指", "Quest Ring"},
        {67, "便笺", "Note"}, {68, "卷轴", "Scroll"}, {69, "地图", "Map"},
        {70, "石板", "Tablet"}, {71, "袋子", "Bag"}, {72, "小袋", "Pouch"},
        {73, "永恒余烬", "Eternal Ember"}
    };
    for (const auto& item : questItems) {
        add({item.zh, item.en, ItemGroup::Quest, 22, item.id, 0, 0, true,
             "任务物品可能影响任务状态；建议先备份存档。"});
    }

    static constexpr NamedId artifacts[] = {
        {0, "宝石神器", "Gem Artifact"}, {1, "王冠神器", "Crown Artifact"},
        {2, "权杖神器", "Scepter Artifact"}, {3, "花瓶神器", "Vase Artifact"},
        {4, "书籍神器", "Book Artifact"}, {5, "雕像神器", "Statue Artifact"},
        {6, "未知神器", "Unknown Artifact"}
    };
    for (const auto& item : artifacts) {
        add({item.zh, item.en, ItemGroup::Artifact, 23, item.id, 0, 5, true,
             "名称与效果还会由 modifier/区域种子生成。"});
    }

    static constexpr NamedId specials[] = {
        {0, "攀爬钉", "Climbing Spikes"}, {1, "滑翔翼", "Glider"},
        {2, "船", "Boat"}, {3, "缰绳", "Reins"},
        {4, "魔法长笛", "Magic Flute"}, {5, "神圣竖琴", "Divine Harp"},
        {6, "小提琴", "Fiddle"}, {7, "天空口哨", "Sky Whistle"},
        {8, "精灵铃", "Spirit Bell"}, {9, "寻宝精灵", "Treasure Spirit"},
        {10, "鲁特琴", "Lute"}, {11, "夜莺", "Nightingale"}, {12, "虚空石", "Void Stone"}
    };
    for (const auto& item : specials) {
        add({item.zh, item.en, ItemGroup::Special, 24, item.id, 0, 0, true, "区域特殊物品。"});
    }

    static constexpr NamedId elixirs[] = {
        {0, "生命灵药", "Elixir of Life"}, {1, "力量灵药", "Elixir of Power"},
        {2, "坚韧灵药", "Elixir of Toughness"}, {3, "理智灵药", "Elixir of Sanity"},
        {4, "柠檬水", "Lemonade"}, {5, "热巧克力", "Hot Chocolate"},
        {6, "绿色冰沙", "Green Smoothie"}
    };
    for (const auto& item : elixirs) {
        add({item.zh, item.en, ItemGroup::Consumable, 28, item.id, 0, 0, true, ""});
    }

    add({"金币", "Gold Coin", ItemGroup::Material, 12, 0, 11, 0, true, ""});
    add({"白金币", "Platinum Coin", ItemGroup::Material, 13, 0, 0, 0, true, ""});
    add({"法力方块", "Mana Cube", ItemGroup::Material, 14, 0, 0, 0, true, ""});
    add({"遗留物", "Leftovers", ItemGroup::Other, 15, 0, 0, 0, true, ""});
    add({"灯", "Lamp", ItemGroup::Special, 25, 0, 0, 0, true, ""});
    add({"眼罩", "Eyepatch", ItemGroup::Armor, 26, 0, 0, 0, true, "特殊装备槽。"});
}

void ItemDatabase::scanLocalizedNames(const std::filesystem::path& dictionary) {
    std::ifstream input(dictionary, std::ios::binary);
    if (!input) {
        logger_.warn("未找到本地 dict_en.xml，跳过 NPC/怪物名称扫描。");
        return;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    const std::string xml = buffer.str();
    const std::regex namePattern(
        R"REGEX(<name\s+id="([^"]+)"[^>]*>([\s\S]*?)</name>)REGEX",
        std::regex::icase);

    std::unordered_set<std::string> existing;
    for (const auto& record : records_) {
        existing.insert(record.nameEn);
    }

    std::size_t count = 0;
    for (std::sregex_iterator it(xml.begin(), xml.end(), namePattern), end; it != end; ++it) {
        std::string english = (*it)[1].str();
        std::string chinese = cleanTranslation((*it)[2].str());
        if (english.empty() || chinese.empty() || existing.contains(english)) {
            continue;
        }
        add({std::move(chinese), english, ItemGroup::EntityName, -1, -1, 0, 0, false,
             "从本地汉化词典提取的名称资源；尚无可安全写入的实体 ID 映射。"});
        existing.insert(english);
        ++count;
    }
    logger_.info("已从本地汉化词典提取 " + std::to_string(count) + " 个 NPC/怪物/地点名称。");
}

bool ItemDatabase::loadCache(const std::filesystem::path& file) {
    try {
        std::ifstream input(file, std::ios::binary);
        if (!input) {
            return false;
        }
        json root;
        input >> root;
        if (root.value("schema", 0) != 2 || !root.contains("records")) {
            return false;
        }
        records_.clear();
        for (const auto& item : root["records"]) {
            records_.push_back({
                item.value("name_zh", ""),
                item.value("name_en", ""),
                static_cast<ItemGroup>(item.value("group", static_cast<int>(ItemGroup::Other))),
                item.value("category", 0),
                item.value("id", 0),
                item.value("material", 0),
                item.value("rarity", 0),
                item.value("spawnable", true),
                item.value("note", "")
            });
        }
        return !records_.empty();
    } catch (...) {
        return false;
    }
}

bool ItemDatabase::saveCache(const std::filesystem::path& file) const {
    try {
        std::error_code error;
        std::filesystem::create_directories(file.parent_path(), error);
        json items = json::array();
        for (const auto& record : records_) {
            items.push_back({
                {"name_zh", record.nameZh}, {"name_en", record.nameEn},
                {"group", static_cast<int>(record.group)}, {"category", record.category},
                {"id", record.id}, {"material", record.material}, {"rarity", record.rarity},
                {"spawnable", record.spawnable}, {"note", record.note}
            });
        }
        std::ofstream output(file, std::ios::binary | std::ios::trunc);
        output << json{{"schema", 2}, {"records", std::move(items)}}.dump(2);
        return static_cast<bool>(output);
    } catch (...) {
        return false;
    }
}

bool ItemDatabase::initialize(
    const std::filesystem::path& gameDirectory,
    const std::filesystem::path& cacheFile) {
    if (loadCache(cacheFile)) {
        logger_.info("已加载物品数据库缓存，共 " + std::to_string(records_.size()) + " 条。");
        return true;
    }
    return rebuild(gameDirectory, cacheFile);
}

bool ItemDatabase::rebuild(
    const std::filesystem::path& gameDirectory,
    const std::filesystem::path& cacheFile) {
    records_.clear();
    buildKnownItems();
    scanLocalizedNames(gameDirectory / "dict_en.xml");
    const bool saved = saveCache(cacheFile);
    logger_.info("物品数据库已重建，共 " + std::to_string(records_.size()) + " 条。");
    if (!saved) {
        logger_.warn("物品数据库可用，但无法写入缓存文件。");
    }
    return !records_.empty();
}

std::vector<std::size_t> ItemDatabase::search(std::string_view text, ItemGroup group) const {
    const std::string query(text);
    std::vector<std::size_t> result;
    result.reserve(records_.size());
    for (std::size_t i = 0; i < records_.size(); ++i) {
        const auto& record = records_[i];
        if (group != ItemGroup::All && record.group != group) {
            continue;
        }
        if (containsInsensitive(record.nameZh, query) ||
            containsInsensitive(record.nameEn, query) ||
            containsInsensitive(record.note, query)) {
            result.push_back(i);
        }
    }
    return result;
}

layout::ItemRaw ItemDatabase::makeItem(
    const ItemRecord& record,
    layout::Vec2i region,
    int quantityRarity,
    std::uint32_t modifier,
    int materialOverride) const {
    layout::ItemRaw item{};
    item.category = static_cast<std::int8_t>(record.category);
    item.id = record.id;
    item.modifier = modifier;
    item.region = region;
    item.rarity = static_cast<std::int8_t>(
        std::clamp(quantityRarity, -1, 100));
    item.material = static_cast<std::int8_t>(
        materialOverride >= 0 ? materialOverride : record.material);
    item.formulaCategory = 0;
    item.spiritCount = 0;
    return item;
}

} // namespace cw
