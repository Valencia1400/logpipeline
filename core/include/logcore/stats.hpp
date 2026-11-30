#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "logcore/log_entry.hpp"

namespace logcore {

struct ServiceStats {
    std::size_t total = 0;
    std::size_t errors = 0;  // lines with level ERROR
};

// The result of analysing a log.
struct Stats {
    std::size_t total_lines = 0;      // non-blank lines
    std::size_t parsed_lines = 0;     // lines that follow the format
    std::size_t malformed_lines = 0;  // non-blank lines that do not
    std::array<std::size_t, kAllLevels.size()> by_level{};  // indexed by Level

    // std::less<> lets us look up with a std::string_view without first
    // building a temporary std::string for every line.
    std::map<std::string, ServiceStats, std::less<>> by_service;

    // Earliest and latest timestamp seen. Empty if no line was parsed.
    // Timestamps have a fixed width and are UTC, so comparing them as text
    // gives the same order as comparing them as times.
    std::string first_timestamp;
    std::string last_timestamp;

    // 1-based numbers of the first malformed lines (capped, see Aggregator).
    std::vector<std::size_t> malformed_line_numbers;
};

// Feeds log lines in one at a time and keeps running statistics.
class Aggregator {
public:
    // `max_malformed_samples` caps how many malformed line numbers are kept, so
    // a huge broken file cannot make the result grow without limit.
    explicit Aggregator(std::size_t max_malformed_samples = 10) noexcept;

    // Adds one line (without its newline). Blank lines are skipped but still
    // count for line numbering, so reported line numbers match the file.
    void add_line(std::string_view line);

    const Stats& stats() const noexcept { return stats_; }

private:
    Stats stats_;
    std::size_t max_malformed_samples_;
    std::size_t line_number_ = 0;
};

// Serialises the statistics as compact JSON. Service names are restricted to
// [A-Za-z0-9._-] by the parser, so they never need escaping.
std::string to_json(const Stats& stats);

}  // namespace logcore
