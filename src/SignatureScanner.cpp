#include "SignatureScanner.h"

#include <Windows.h>

#include <algorithm>
#include <charconv>
#include <sstream>
#include <string>

namespace cw {
namespace {

bool readableProtection(DWORD protection) {
    if ((protection & PAGE_GUARD) != 0 || protection == PAGE_NOACCESS) {
        return false;
    }
    const DWORD base = protection & 0xFF;
    return base == PAGE_READONLY ||
           base == PAGE_READWRITE ||
           base == PAGE_WRITECOPY ||
           base == PAGE_EXECUTE_READ ||
           base == PAGE_EXECUTE_READWRITE ||
           base == PAGE_EXECUTE_WRITECOPY;
}

} // namespace

std::vector<int> SignatureScanner::parse(std::string_view pattern) {
    std::vector<int> bytes;
    std::istringstream stream{std::string(pattern)};
    std::string token;
    while (stream >> token) {
        if (token == "?" || token == "??") {
            bytes.push_back(-1);
            continue;
        }
        unsigned int value = 0;
        const auto [end, error] = std::from_chars(
            token.data(),
            token.data() + token.size(),
            value,
            16);
        if (error != std::errc{} || end != token.data() + token.size() || value > 0xFF) {
            return {};
        }
        bytes.push_back(static_cast<int>(value));
    }
    return bytes;
}

std::optional<std::uint64_t> SignatureScanner::scan(std::string_view pattern) const {
    const auto wanted = parse(pattern);
    if (wanted.empty() || !memory_.attached()) {
        return std::nullopt;
    }

    const auto moduleStart = memory_.mainModule().base;
    const auto moduleEnd = moduleStart + memory_.mainModule().size;
    auto cursor = moduleStart;

    while (cursor < moduleEnd) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQueryEx(
                memory_.handle(),
                reinterpret_cast<LPCVOID>(cursor),
                &info,
                sizeof(info)) == 0) {
            break;
        }

        const auto regionStart = std::max(
            cursor,
            reinterpret_cast<std::uint64_t>(info.BaseAddress));
        const auto rawEnd = reinterpret_cast<std::uint64_t>(info.BaseAddress) + info.RegionSize;
        const auto regionEnd = std::min(rawEnd, moduleEnd);

        if (info.State == MEM_COMMIT &&
            readableProtection(info.Protect) &&
            regionEnd > regionStart) {
            const auto length = static_cast<std::size_t>(regionEnd - regionStart);
            auto bytes = memory_.readBytes(regionStart, length);
            if (!bytes.empty() && bytes.size() >= wanted.size()) {
                const auto last = bytes.size() - wanted.size();
                for (std::size_t i = 0; i <= last; ++i) {
                    bool match = true;
                    for (std::size_t j = 0; j < wanted.size(); ++j) {
                        if (wanted[j] >= 0 &&
                            std::to_integer<unsigned int>(bytes[i + j]) !=
                                static_cast<unsigned int>(wanted[j])) {
                            match = false;
                            break;
                        }
                    }
                    if (match) {
                        return regionStart + i;
                    }
                }
            }
        }
        cursor = rawEnd > cursor ? rawEnd : cursor + 0x1000;
    }
    return std::nullopt;
}

std::optional<std::uint64_t> SignatureScanner::resolveRipRelative(
    std::uint64_t instruction,
    std::size_t displacementOffset,
    std::size_t instructionLength) const {
    const auto displacement = memory_.read<std::int32_t>(instruction + displacementOffset);
    if (!displacement) {
        return std::nullopt;
    }
    return instruction + instructionLength + static_cast<std::int64_t>(*displacement);
}

} // namespace cw
