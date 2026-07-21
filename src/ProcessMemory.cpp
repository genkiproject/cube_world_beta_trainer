#include "ProcessMemory.h"

#include <algorithm>
#include <array>
#include <cwctype>
#include <sstream>

namespace cw {
namespace {

std::wstring lower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}

bool isReadableProtection(DWORD protection) {
    if ((protection & PAGE_GUARD) != 0 || protection == PAGE_NOACCESS) {
        return false;
    }
    const auto base = protection & 0xFF;
    return base == PAGE_READONLY ||
           base == PAGE_READWRITE ||
           base == PAGE_WRITECOPY ||
           base == PAGE_EXECUTE_READ ||
           base == PAGE_EXECUTE_READWRITE ||
           base == PAGE_EXECUTE_WRITECOPY;
}

std::string narrowAscii(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int count = WideCharToMultiByte(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(value.size()),
        nullptr,
        0,
        nullptr,
        nullptr);
    std::string output(static_cast<std::size_t>(count), '\0');
    WideCharToMultiByte(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(value.size()),
        output.data(),
        count,
        nullptr,
        nullptr);
    return output;
}

} // namespace

ProcessMemory::ProcessMemory(Logger& logger) : logger_(logger) {}

ProcessMemory::~ProcessMemory() {
    detach();
}

std::optional<DWORD> ProcessMemory::findProcess(
    const std::vector<std::wstring>& names,
    std::wstring& matchedName) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    std::vector<std::wstring> lowered;
    lowered.reserve(names.size());
    for (const auto& name : names) {
        lowered.push_back(lower(name));
    }

    struct Candidate {
        DWORD id;
        std::wstring name;
    };
    std::vector<Candidate> candidates;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            candidates.push_back({entry.th32ProcessID, entry.szExeFile});
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    for (const auto& wanted : lowered) {
        const auto found = std::find_if(
            candidates.begin(),
            candidates.end(),
            [&](const Candidate& candidate) {
                return lower(candidate.name) == wanted;
            });
        if (found != candidates.end()) {
            matchedName = found->name;
            return found->id;
        }
    }
    return std::nullopt;
}

std::optional<ModuleInfo> ProcessMemory::findMainModule(
    DWORD processId,
    const std::wstring& processName) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::optional<ModuleInfo> result;
    if (Module32FirstW(snapshot, &entry)) {
        do {
            if (lower(entry.szModule) == lower(processName)) {
                result = ModuleInfo{
                    reinterpret_cast<std::uint64_t>(entry.modBaseAddr),
                    static_cast<std::size_t>(entry.modBaseSize),
                    entry.szModule,
                    entry.szExePath
                };
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return result;
}

bool ProcessMemory::attach(const std::vector<std::wstring>& processNames) {
    detach();
    std::wstring matched;
    const auto id = findProcess(processNames, matched);
    if (!id) {
        return false;
    }

    constexpr DWORD access = PROCESS_CREATE_THREAD |
                             PROCESS_QUERY_INFORMATION |
                             PROCESS_VM_READ |
                             PROCESS_VM_WRITE |
                             PROCESS_VM_OPERATION;
    HANDLE handle = OpenProcess(access, FALSE, *id);
    if (!handle) {
        std::ostringstream stream;
        stream << "OpenProcess 失败，Windows 错误码: " << GetLastError();
        logger_.error(stream.str());
        return false;
    }

    const auto module = findMainModule(*id, matched);
    if (!module) {
        CloseHandle(handle);
        logger_.error("已找到进程，但无法读取主模块信息。");
        return false;
    }

    process_ = handle;
    processId_ = *id;
    processName_ = matched;
    mainModule_ = *module;

    std::ostringstream stream;
    stream << "已附加进程 " << narrowAscii(matched)
           << " (PID " << processId_ << ", 模块大小 0x"
           << std::hex << mainModule_.size << ')';
    logger_.info(stream.str());
    return true;
}

void ProcessMemory::detach() {
    if (process_) {
        CloseHandle(process_);
    }
    process_ = nullptr;
    processId_ = 0;
    processName_.clear();
    mainModule_ = {};
}

bool ProcessMemory::attached() const {
    return process_ != nullptr && alive();
}

bool ProcessMemory::alive() const {
    if (!process_) {
        return false;
    }
    DWORD code = 0;
    return GetExitCodeProcess(process_, &code) && code == STILL_ACTIVE;
}

bool ProcessMemory::readRaw(std::uint64_t address, void* output, std::size_t size) const {
    if (!process_ || address == 0 || output == nullptr || size == 0) {
        return false;
    }
    SIZE_T read = 0;
    return ReadProcessMemory(
               process_,
               reinterpret_cast<LPCVOID>(address),
               output,
               size,
               &read) != FALSE &&
           read == size;
}

bool ProcessMemory::writeRaw(
    std::uint64_t address,
    const void* data,
    std::size_t size,
    bool executable) {
    if (!process_ || address == 0 || data == nullptr || size == 0) {
        return false;
    }

    DWORD oldProtection = 0;
    const DWORD desired = executable ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE;
    const bool changed = VirtualProtectEx(
        process_,
        reinterpret_cast<LPVOID>(address),
        size,
        desired,
        &oldProtection) != FALSE;

    SIZE_T written = 0;
    const bool ok = WriteProcessMemory(
                        process_,
                        reinterpret_cast<LPVOID>(address),
                        data,
                        size,
                        &written) != FALSE &&
                    written == size;

    if (changed) {
        DWORD ignored = 0;
        VirtualProtectEx(
            process_,
            reinterpret_cast<LPVOID>(address),
            size,
            oldProtection,
            &ignored);
    }
    if (executable) {
        FlushInstructionCache(process_, reinterpret_cast<LPCVOID>(address), size);
    }
    return ok;
}

bool ProcessMemory::readable(std::uint64_t address, std::size_t size) const {
    if (!process_ || address == 0 || size == 0) {
        return false;
    }
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQueryEx(
            process_,
            reinterpret_cast<LPCVOID>(address),
            &info,
            sizeof(info)) == 0) {
        return false;
    }
    const auto start = reinterpret_cast<std::uint64_t>(info.BaseAddress);
    const auto end = start + info.RegionSize;
    return info.State == MEM_COMMIT &&
           isReadableProtection(info.Protect) &&
           address >= start &&
           address + size >= address &&
           address + size <= end;
}

std::optional<std::uint64_t> ProcessMemory::remoteModuleBase(
    const std::wstring& moduleName) const {
    if (!processId_) {
        return std::nullopt;
    }
    const HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
        processId_);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::optional<std::uint64_t> result;
    if (Module32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szModule, moduleName.c_str()) == 0) {
                result = reinterpret_cast<std::uint64_t>(entry.modBaseAddr);
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return result;
}

std::optional<std::uint64_t> ProcessMemory::remoteCallFourArguments(
    std::uint64_t function,
    const std::array<std::uint64_t, 4>& arguments) const {
    if (!process_ || !function) {
        return std::nullopt;
    }

    constexpr std::size_t kPageSize = 0x1000;
    constexpr std::size_t kResultOffset = 0x100;
    auto* remotePage = VirtualAllocEx(
        process_,
        nullptr,
        kPageSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE);
    if (!remotePage) {
        logger_.error(
            "远程调用临时页分配失败，Windows 错误码: " +
            std::to_string(GetLastError()));
        return std::nullopt;
    }
    const auto remoteBase = reinterpret_cast<std::uint64_t>(remotePage);
    const auto resultAddress = remoteBase + kResultOffset;

    // Windows x64 thunk. RCX/RDX/R8/R9 carry the first four arguments:
    //   sub rsp, 28h; mov rcx, a0; mov rdx, a1; mov r8, a2; mov r9, a3
    //   mov rax, function; call rax
    //   mov [resultAddress], rax; add rsp, 28h; xor eax, eax; ret
    std::vector<std::byte> thunk{
        std::byte{0x48}, std::byte{0x83}, std::byte{0xEC}, std::byte{0x28},
        std::byte{0x48}, std::byte{0xB9}
    };
    const auto appendU64 = [&](std::uint64_t value) {
        const auto* bytes = reinterpret_cast<const std::byte*>(&value);
        thunk.insert(thunk.end(), bytes, bytes + sizeof(value));
    };
    appendU64(arguments[0]);
    thunk.push_back(std::byte{0x48});
    thunk.push_back(std::byte{0xBA});
    appendU64(arguments[1]);
    thunk.push_back(std::byte{0x49});
    thunk.push_back(std::byte{0xB8});
    appendU64(arguments[2]);
    thunk.push_back(std::byte{0x49});
    thunk.push_back(std::byte{0xB9});
    appendU64(arguments[3]);
    thunk.push_back(std::byte{0x48});
    thunk.push_back(std::byte{0xB8});
    appendU64(function);
    thunk.push_back(std::byte{0xFF});
    thunk.push_back(std::byte{0xD0});
    thunk.push_back(std::byte{0x48});
    thunk.push_back(std::byte{0xA3});
    appendU64(resultAddress);
    const std::array<std::byte, 7> epilogue{
        std::byte{0x48}, std::byte{0x83}, std::byte{0xC4}, std::byte{0x28},
        std::byte{0x33}, std::byte{0xC0}, std::byte{0xC3}
    };
    thunk.insert(thunk.end(), epilogue.begin(), epilogue.end());

    SIZE_T written = 0;
    const bool staged = WriteProcessMemory(
                            process_,
                            remotePage,
                            thunk.data(),
                            thunk.size(),
                            &written) != FALSE &&
                        written == thunk.size();
    if (!staged) {
        logger_.error(
            "远程调用 thunk 写入失败，Windows 错误码: " +
            std::to_string(GetLastError()));
        VirtualFreeEx(process_, remotePage, 0, MEM_RELEASE);
        return std::nullopt;
    }
    FlushInstructionCache(process_, remotePage, thunk.size());

    const HANDLE thread = CreateRemoteThread(
        process_,
        nullptr,
        0,
        reinterpret_cast<LPTHREAD_START_ROUTINE>(remotePage),
        nullptr,
        0,
        nullptr);
    if (!thread) {
        logger_.error(
            "CreateRemoteThread 失败，Windows 错误码: " +
            std::to_string(GetLastError()));
        VirtualFreeEx(process_, remotePage, 0, MEM_RELEASE);
        return std::nullopt;
    }
    const DWORD wait = WaitForSingleObject(thread, 5'000);
    CloseHandle(thread);
    if (wait != WAIT_OBJECT_0) {
        logger_.error(
            "远程调用等待失败，等待结果: " + std::to_string(wait) +
            "，Windows 错误码: " + std::to_string(GetLastError()));
        // The thread may still reference the thunk; leave the temporary page
        // allocated rather than introducing a use-after-free.
        return std::nullopt;
    }

    std::uint64_t result = 0;
    SIZE_T read = 0;
    const bool readResult =
        ReadProcessMemory(
            process_,
            reinterpret_cast<LPCVOID>(resultAddress),
            &result,
            sizeof(result),
            &read) != FALSE &&
        read == sizeof(result);
    VirtualFreeEx(process_, remotePage, 0, MEM_RELEASE);
    if (!readResult) {
        logger_.error(
            "远程调用返回值读取失败，Windows 错误码: " +
            std::to_string(GetLastError()));
        return std::nullopt;
    }
    return result;
}

std::optional<std::uint64_t> ProcessMemory::remoteMalloc(std::size_t size) const {
    if (!process_ || size == 0) {
        return std::nullopt;
    }
    HMODULE localUcrt = GetModuleHandleW(L"ucrtbase.dll");
    if (!localUcrt) {
        localUcrt = LoadLibraryW(L"ucrtbase.dll");
    }
    const auto remoteUcrt = remoteModuleBase(L"ucrtbase.dll");
    if (!localUcrt || !remoteUcrt) {
        logger_.error("无法定位本地或游戏进程中的 ucrtbase.dll。");
        return std::nullopt;
    }
    const auto localMalloc = GetProcAddress(localUcrt, "malloc");
    if (!localMalloc) {
        logger_.error("无法定位 ucrtbase!malloc。");
        return std::nullopt;
    }
    const auto offset =
        reinterpret_cast<std::uint64_t>(localMalloc) -
        reinterpret_cast<std::uint64_t>(localUcrt);
    const auto result = remoteCallFourArguments(
        *remoteUcrt + offset,
        {static_cast<std::uint64_t>(size), 0, 0, 0});
    if (!result || *result == 0) {
        logger_.error("游戏进程中的 ucrtbase!malloc 返回空指针。");
        return std::nullopt;
    }
    return result;
}

bool ProcessMemory::remoteFree(std::uint64_t address) const {
    if (!process_ || !address) {
        return false;
    }
    HMODULE localUcrt = GetModuleHandleW(L"ucrtbase.dll");
    if (!localUcrt) {
        localUcrt = LoadLibraryW(L"ucrtbase.dll");
    }
    const auto remoteUcrt = remoteModuleBase(L"ucrtbase.dll");
    if (!localUcrt || !remoteUcrt) {
        return false;
    }
    const auto localFree = GetProcAddress(localUcrt, "free");
    if (!localFree) {
        return false;
    }
    const auto offset =
        reinterpret_cast<std::uint64_t>(localFree) -
        reinterpret_cast<std::uint64_t>(localUcrt);
    return remoteCallFourArguments(
               *remoteUcrt + offset,
               {address, 0, 0, 0})
        .has_value();
}

std::vector<std::byte> ProcessMemory::readBytes(std::uint64_t address, std::size_t size) const {
    std::vector<std::byte> result(size);
    if (!readRaw(address, result.data(), result.size())) {
        result.clear();
    }
    return result;
}

} // namespace cw
