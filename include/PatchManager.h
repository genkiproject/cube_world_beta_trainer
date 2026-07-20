#pragma once

#include "Logger.h"
#include "ProcessMemory.h"
#include "SignatureScanner.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cw {

struct BytePatch {
    std::string id;
    std::string pattern;
    std::ptrdiff_t offset{};
    std::vector<std::byte> expected;
    std::vector<std::byte> replacement;
    std::uint64_t address{};
    bool enabled{};
    bool resolved{};
};

class PatchManager {
public:
    PatchManager(ProcessMemory& memory, Logger& logger);

    void reset();
    bool restoreAll();
    bool resolveDefaults();
    bool setEnabled(const std::string& id, bool enabled);
    [[nodiscard]] bool enabled(const std::string& id) const;
    [[nodiscard]] bool resolved(const std::string& id) const;

private:
    static std::vector<std::byte> bytes(std::initializer_list<unsigned int> values);
    BytePatch* find(const std::string& id);
    const BytePatch* find(const std::string& id) const;

    ProcessMemory& memory_;
    Logger& logger_;
    std::vector<BytePatch> patches_;
};

} // namespace cw
