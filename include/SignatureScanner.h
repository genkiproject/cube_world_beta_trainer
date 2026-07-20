#pragma once

#include "ProcessMemory.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace cw {

class SignatureScanner {
public:
    explicit SignatureScanner(const ProcessMemory& memory) : memory_(memory) {}

    [[nodiscard]] std::optional<std::uint64_t> scan(std::string_view pattern) const;
    [[nodiscard]] std::optional<std::uint64_t> resolveRipRelative(
        std::uint64_t instruction,
        std::size_t displacementOffset,
        std::size_t instructionLength) const;

    static std::vector<int> parse(std::string_view pattern);

private:
    const ProcessMemory& memory_;
};

} // namespace cw
