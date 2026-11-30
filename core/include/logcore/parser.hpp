#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "logcore/log_entry.hpp"

namespace logcore {

// Longest accepted service name. Keeps one bad line from creating huge keys.
inline constexpr std::size_t kMaxServiceLength = 64;

// Log line format (version 1):
//
//   <timestamp> <LEVEL> <service> <message>
//
//   timestamp  UTC, exactly "YYYY-MM-DDTHH:MM:SSZ", and a real calendar time
//   LEVEL      DEBUG, INFO, WARN or ERROR (upper case)
//   service    1-64 characters from [A-Za-z0-9._-]
//   message    the rest of the line, at least one character
//
// Fields are separated by a single space. A trailing '\r' (Windows line
// ending) is ignored.
//
// Returns std::nullopt if the line does not follow the format.
std::optional<LogEntry> parse_line(std::string_view line) noexcept;

// True if `timestamp` is exactly "YYYY-MM-DDTHH:MM:SSZ" and a real date and
// time (month 1-12, day valid for that month including leap years, hour < 24,
// minute < 60, second < 60).
bool is_valid_timestamp(std::string_view timestamp) noexcept;

}  // namespace logcore
