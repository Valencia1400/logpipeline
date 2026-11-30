#pragma once

#include <array>
#include <string_view>

namespace logcore {

enum class Level { Debug, Info, Warn, Error };

// Every level, in the order used for counting and for the JSON output.
inline constexpr std::array<Level, 4> kAllLevels = {Level::Debug, Level::Info, Level::Warn, Level::Error};

constexpr std::string_view to_string(Level level) noexcept {
    switch (level) {
        case Level::Debug: return "DEBUG";
        case Level::Info: return "INFO";
        case Level::Warn: return "WARN";
        case Level::Error: return "ERROR";
    }
    return "UNKNOWN";  // not reachable for valid values; keeps compilers happy
}

// One successfully parsed log line.
//
// The string_views point INTO the line that was parsed. Nothing is copied,
// which makes parsing fast, but it also means an entry is only valid while the
// original line buffer is alive. Copy the fields into std::string if you need
// to keep them longer.
struct LogEntry {
    std::string_view timestamp;  // "2026-11-30T10:15:32Z"
    Level level;
    std::string_view service;
    std::string_view message;
};

}  // namespace logcore
