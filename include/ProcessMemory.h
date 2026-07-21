#pragma once

#include "Logger.h"

#include <Windows.h>
#include <TlHelp32.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace cw {

struct ModuleInfo {
    std::uint64_t base{};
    std::size_t size{};
    std::wstring name;
    std::filesystem::path path;
};

class ProcessMemory {
public:
    explicit ProcessMemory(Logger& logger);
    ~ProcessMemory();

    ProcessMemory(const ProcessMemory&) = delete;
    ProcessMemory& operator=(const ProcessMemory&) = delete;

    bool attach(const std::vector<std::wstring>& processNames);
    void detach();
    [[nodiscard]] bool attached() const;
    [[nodiscard]] bool alive() const;

    [[nodiscard]] DWORD processId() const { return processId_; }
    [[nodiscard]] HANDLE handle() const { return process_; }
    [[nodiscard]] const std::wstring& processName() const { return processName_; }
    [[nodiscard]] const ModuleInfo& mainModule() const { return mainModule_; }

    bool readRaw(std::uint64_t address, void* output, std::size_t size) const;
    bool writeRaw(std::uint64_t address, const void* data, std::size_t size, bool executable = false);
    [[nodiscard]] bool readable(std::uint64_t address, std::size_t size = 1) const;
    [[nodiscard]] std::optional<std::uint64_t> remoteMalloc(std::size_t size) const;
    bool remoteFree(std::uint64_t address) const;
    [[nodiscard]] std::optional<std::uint64_t> remoteCallFourArguments(
        std::uint64_t function,
        const std::array<std::uint64_t, 4>& arguments) const;

    template <typename T>
    [[nodiscard]] std::optional<T> read(std::uint64_t address) const {
        T value{};
        if (!readRaw(address, &value, sizeof(T))) {
            return std::nullopt;
        }
        return value;
    }

    template <typename T>
    bool write(std::uint64_t address, const T& value) {
        return writeRaw(address, &value, sizeof(T));
    }

    [[nodiscard]] std::vector<std::byte> readBytes(std::uint64_t address, std::size_t size) const;

private:
    static std::optional<DWORD> findProcess(const std::vector<std::wstring>& names, std::wstring& matchedName);
    static std::optional<ModuleInfo> findMainModule(DWORD processId, const std::wstring& processName);
    [[nodiscard]] std::optional<std::uint64_t> remoteModuleBase(
        const std::wstring& moduleName) const;
    Logger& logger_;
    HANDLE process_{};
    DWORD processId_{};
    std::wstring processName_;
    ModuleInfo mainModule_;
};

} // namespace cw
