#include "logcore/parser.hpp"

#include <array>
#include <cstddef>

namespace logcore {
namespace {

constexpr std::size_t kTimestampLength = 20;  // "2026-11-30T10:15:32Z"

constexpr bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }

// Reads `count` digits starting at `pos` and returns their value.
// Returns -1 if any of those characters is not a digit.
int read_digits(std::string_view text, std::size_t pos, std::size_t count) noexcept {
    int value = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const char c = text[pos + i];
        if (!is_digit(c)) {
            return -1;
        }
        value = value * 10 + (c - '0');
    }
    return value;
}

constexpr bool is_leap_year(int year) noexcept {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// `month` must be 1-12.
constexpr int days_in_month(int year, int month) noexcept {
    constexpr std::array<int, 12> days = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap_year(year)) {
        return 29;
    }
    return days[static_cast<std::size_t>(month - 1)];
}

std::optional<Level> parse_level(std::string_view text) noexcept {
    if (text == "DEBUG") return Level::Debug;
    if (text == "INFO") return Level::Info;
    if (text == "WARN") return Level::Warn;
    if (text == "ERROR") return Level::Error;
    return std::nullopt;
}

// Explicit character ranges instead of std::isalnum, because isalnum depends
// on the current locale and we want the same answer on every machine.
constexpr bool is_service_char(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || is_digit(c) || c == '.' || c == '_' || c == '-';
}

bool is_valid_service(std::string_view text) noexcept {
    if (text.empty() || text.size() > kMaxServiceLength) {
        return false;
    }
    for (const char c : text) {
        if (!is_service_char(c)) {
            return false;
        }
    }
    return true;
}

// Moves everything before the first space into `token` and removes it (and the
// space) from the front of `rest`. Returns false if there is no space left.
bool take_token(std::string_view& rest, std::string_view& token) noexcept {
    const std::size_t pos = rest.find(' ');
    if (pos == std::string_view::npos) {
        return false;
    }
    token = rest.substr(0, pos);
    rest.remove_prefix(pos + 1);
    return true;
}

}  // namespace

bool is_valid_timestamp(std::string_view ts) noexcept {
    if (ts.size() != kTimestampLength) {
        return false;
    }
    if (ts[4] != '-' || ts[7] != '-' || ts[10] != 'T' || ts[13] != ':' || ts[16] != ':' || ts[19] != 'Z') {
        return false;
    }

    const int year = read_digits(ts, 0, 4);
    const int month = read_digits(ts, 5, 2);
    const int day = read_digits(ts, 8, 2);
    const int hour = read_digits(ts, 11, 2);
    const int minute = read_digits(ts, 14, 2);
    const int second = read_digits(ts, 17, 2);

    if (year < 0 || month < 0 || day < 0 || hour < 0 || minute < 0 || second < 0) {
        return false;  // a non-digit was found
    }
    if (month < 1 || month > 12) {
        return false;
    }
    if (day < 1 || day > days_in_month(year, month)) {
        return false;
    }
    return hour < 24 && minute < 60 && second < 60;
}

std::optional<LogEntry> parse_line(std::string_view line) noexcept {
    if (!line.empty() && line.back() == '\r') {
        line.remove_suffix(1);
    }

    std::string_view rest = line;
    std::string_view timestamp;
    std::string_view level_text;
    std::string_view service;
    if (!take_token(rest, timestamp) || !take_token(rest, level_text) || !take_token(rest, service)) {
        return std::nullopt;
    }
    // Whatever is left after the three tokens is the message.

    const std::optional<Level> level = parse_level(level_text);
    if (!level || !is_valid_timestamp(timestamp) || !is_valid_service(service) || rest.empty()) {
        return std::nullopt;
    }
    return LogEntry{timestamp, *level, service, rest};
}

}  // namespace logcore
