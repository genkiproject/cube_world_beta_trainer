#include "Logger.h"

#include <chrono>
#include <iomanip>
#include <sstream>

namespace cw {
namespace {

std::string nowText() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
    localtime_s(&local, &time);
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return stream.str();
}

const char* levelText(LogLevel level) {
    switch (level) {
    case LogLevel::Info: return "INFO";
    case LogLevel::Warning: return "WARN";
    case LogLevel::Error: return "ERROR";
    case LogLevel::Debug: return "DEBUG";
    }
    return "UNKNOWN";
}

} // namespace

bool Logger::initialize(const std::filesystem::path& directory) {
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    file_.open(directory / "trainer.log", std::ios::out | std::ios::app | std::ios::binary);
    return file_.is_open();
}

void Logger::log(LogLevel level, std::string message) {
    LogEntry entry{level, nowText(), std::move(message)};
    std::scoped_lock lock(mutex_);
    entries_.push_back(entry);
    while (entries_.size() > 1000) {
        entries_.pop_front();
    }
    if (file_) {
        file_ << '[' << entry.timestamp << "] [" << levelText(entry.level) << "] "
              << entry.message << '\n';
        file_.flush();
    }
}

void Logger::info(std::string message) { log(LogLevel::Info, std::move(message)); }
void Logger::warn(std::string message) { log(LogLevel::Warning, std::move(message)); }
void Logger::error(std::string message) { log(LogLevel::Error, std::move(message)); }
void Logger::debug(std::string message) { log(LogLevel::Debug, std::move(message)); }

std::vector<LogEntry> Logger::entries() const {
    std::scoped_lock lock(mutex_);
    return {entries_.begin(), entries_.end()};
}

void Logger::clear() {
    std::scoped_lock lock(mutex_);
    entries_.clear();
}

} // namespace cw
