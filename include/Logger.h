#pragma once

#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace cw {

enum class LogLevel {
    Info,
    Warning,
    Error,
    Debug
};

struct LogEntry {
    LogLevel level{};
    std::string timestamp;
    std::string message;
};

class Logger {
public:
    bool initialize(const std::filesystem::path& directory);
    void log(LogLevel level, std::string message);
    void info(std::string message);
    void warn(std::string message);
    void error(std::string message);
    void debug(std::string message);

    [[nodiscard]] std::vector<LogEntry> entries() const;
    void clear();

private:
    mutable std::mutex mutex_;
    std::deque<LogEntry> entries_;
    std::ofstream file_;
};

} // namespace cw
