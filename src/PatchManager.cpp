#include "PatchManager.h"

#include <algorithm>
#include <sstream>

namespace cw {

std::vector<std::byte> PatchManager::bytes(std::initializer_list<unsigned int> values) {
    std::vector<std::byte> result;
    result.reserve(values.size());
    for (const auto value : values) {
        result.push_back(static_cast<std::byte>(value & 0xFF));
    }
    return result;
}

PatchManager::PatchManager(ProcessMemory& memory, Logger& logger)
    : memory_(memory), logger_(logger) {
    patches_.push_back({
        "equip_anything",
        "48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 C0 00 00 00 "
        "0F B6 01 4C 8B C9 3C 02 0F 84 ?? ?? ?? ??",
        -7,
        bytes({0x48, 0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00}),
        bytes({0xB0, 0x01, 0xC3, 0x90, 0x90, 0x90, 0x90})
    });
    patches_.push_back({
        "unrestricted_region_spawns",
        "83 F8 02 74 0D 83 F8 07 74 08 85 C0 0F ?? 79 FF FF FF",
        13,
        bytes({0x85}),
        bytes({0x80})
    });
}

void PatchManager::reset() {
    for (auto& patch : patches_) {
        patch.address = 0;
        patch.enabled = false;
        patch.resolved = false;
    }
}

bool PatchManager::restoreAll() {
    bool restored = true;
    for (auto& patch : patches_) {
        if (patch.enabled && !setEnabled(patch.id, false)) {
            restored = false;
        }
    }
    return restored;
}

bool PatchManager::resolveDefaults() {
    SignatureScanner scanner(memory_);
    bool all = true;
    for (auto& patch : patches_) {
        const auto result = scanner.scan(patch.pattern);
        if (!result) {
            logger_.warn("补丁特征码未找到: " + patch.id);
            all = false;
            continue;
        }
        patch.address = static_cast<std::uint64_t>(
            static_cast<std::int64_t>(*result) +
            static_cast<std::int64_t>(patch.offset));
        const auto current = memory_.readBytes(patch.address, patch.expected.size());
        patch.resolved = current == patch.expected || current == patch.replacement;
        patch.enabled = current == patch.replacement;
        if (!patch.resolved) {
            logger_.warn("补丁地址内容与预期不符，已拒绝启用: " + patch.id);
            all = false;
        } else {
            std::ostringstream stream;
            stream << "补丁已定位 " << patch.id << " @ 0x" << std::hex << patch.address;
            logger_.info(stream.str());
        }
    }
    return all;
}

BytePatch* PatchManager::find(const std::string& id) {
    const auto it = std::find_if(patches_.begin(), patches_.end(),
                                 [&](const BytePatch& patch) { return patch.id == id; });
    return it == patches_.end() ? nullptr : &*it;
}

const BytePatch* PatchManager::find(const std::string& id) const {
    const auto it = std::find_if(patches_.begin(), patches_.end(),
                                 [&](const BytePatch& patch) { return patch.id == id; });
    return it == patches_.end() ? nullptr : &*it;
}

bool PatchManager::setEnabled(const std::string& id, bool enabledValue) {
    auto* patch = find(id);
    if (!patch || !patch->resolved || !memory_.attached()) {
        logger_.warn("补丁尚未安全定位，操作已取消: " + id);
        return false;
    }
    if (patch->enabled == enabledValue) {
        return true;
    }
    const auto current = memory_.readBytes(patch->address, patch->expected.size());
    const auto& validCurrent = enabledValue ? patch->expected : patch->replacement;
    if (current != validCurrent) {
        logger_.error("补丁原始字节发生变化，拒绝写入: " + id);
        return false;
    }
    const auto& next = enabledValue ? patch->replacement : patch->expected;
    if (!memory_.writeRaw(patch->address, next.data(), next.size(), true)) {
        logger_.error("补丁写入失败: " + id);
        return false;
    }
    patch->enabled = enabledValue;
    logger_.info(std::string(enabledValue ? "已启用补丁: " : "已还原补丁: ") + id);
    return true;
}

bool PatchManager::enabled(const std::string& id) const {
    const auto* patch = find(id);
    return patch && patch->enabled;
}

bool PatchManager::resolved(const std::string& id) const {
    const auto* patch = find(id);
    return patch && patch->resolved;
}

} // namespace cw
