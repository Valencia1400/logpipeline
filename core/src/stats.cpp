#include "logcore/stats.hpp"

#include "logcore/parser.hpp"

namespace logcore {
namespace {

bool is_blank(std::string_view line) noexcept {
    for (const char c : line) {
        if (c != ' ' && c != '\t' && c != '\r') {
            return false;
        }
    }
    return true;
}

void append_json_string_or_null(std::string& out, const std::string& value) {
    if (value.empty()) {
        out += "null";
        return;
    }
    out += '"';
    out += value;  // fixed-format timestamp: only digits and "-T:Z"
    out += '"';
}

}  // namespace

Aggregator::Aggregator(std::size_t max_malformed_samples) noexcept
    : max_malformed_samples_(max_malformed_samples) {}

void Aggregator::add_line(std::string_view line) {
    ++line_number_;
    if (is_blank(line)) {
        return;
    }
    ++stats_.total_lines;

    const std::optional<LogEntry> entry = parse_line(line);
    if (!entry) {
        ++stats_.malformed_lines;
        if (stats_.malformed_line_numbers.size() < max_malformed_samples_) {
            stats_.malformed_line_numbers.push_back(line_number_);
        }
        return;
    }
    ++stats_.parsed_lines;
    ++stats_.by_level[static_cast<std::size_t>(entry->level)];

    auto it = stats_.by_service.find(entry->service);
    if (it == stats_.by_service.end()) {
        // First time we see this service: only now do we allocate a std::string.
        it = stats_.by_service.emplace(std::string(entry->service), ServiceStats{}).first;
    }
    ++it->second.total;
    if (entry->level == Level::Error) {
        ++it->second.errors;
    }

    if (stats_.first_timestamp.empty() || entry->timestamp < stats_.first_timestamp) {
        stats_.first_timestamp = std::string(entry->timestamp);
    }
    if (stats_.last_timestamp.empty() || entry->timestamp > stats_.last_timestamp) {
        stats_.last_timestamp = std::string(entry->timestamp);
    }
}

std::string to_json(const Stats& stats) {
    std::string out;
    out += "{\"total_lines\":" + std::to_string(stats.total_lines);
    out += ",\"parsed_lines\":" + std::to_string(stats.parsed_lines);
    out += ",\"malformed_lines\":" + std::to_string(stats.malformed_lines);

    out += ",\"by_level\":{";
    bool first = true;
    for (const Level level : kAllLevels) {
        if (!first) {
            out += ',';
        }
        first = false;
        out += '"';
        out += to_string(level);
        out += "\":" + std::to_string(stats.by_level[static_cast<std::size_t>(level)]);
    }
    out += '}';

    out += ",\"by_service\":{";
    first = true;
    for (const auto& [name, service] : stats.by_service) {
        if (!first) {
            out += ',';
        }
        first = false;
        out += '"' + name + "\":{\"total\":" + std::to_string(service.total) +
               ",\"errors\":" + std::to_string(service.errors) + '}';
    }
    out += '}';

    out += ",\"first_timestamp\":";
    append_json_string_or_null(out, stats.first_timestamp);
    out += ",\"last_timestamp\":";
    append_json_string_or_null(out, stats.last_timestamp);

    out += ",\"malformed_line_numbers\":[";
    first = true;
    for (const std::size_t number : stats.malformed_line_numbers) {
        if (!first) {
            out += ',';
        }
        first = false;
        out += std::to_string(number);
    }
    out += "]}";
    return out;
}

}  // namespace logcore
