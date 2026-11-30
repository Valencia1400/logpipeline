// logparse: reads a log file (or standard input) and prints statistics as JSON.

#include <charconv>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>

#include "logcore/stats.hpp"

#ifndef LOGPARSE_VERSION
#define LOGPARSE_VERSION "dev"
#endif

namespace {

void print_usage(std::ostream& out) {
    out << "Usage: logparse [--max-malformed N] <file | ->\n"
           "\n"
           "Reads a log file ('-' means standard input) and prints statistics as JSON.\n"
           "Line format: <UTC timestamp> <LEVEL> <service> <message>\n"
           "\n"
           "Options:\n"
           "  --max-malformed N  keep at most N malformed line numbers (default 10)\n"
           "  --version          print the version\n"
           "  --help             print this help\n"
           "\n"
           "Exit codes: 0 success (malformed lines are reported in the JSON),\n"
           "            2 bad arguments or the input could not be read.\n";
}

bool parse_count(std::string_view text, std::size_t& value) {
    const char* const end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

// Returns false if reading failed part-way (for example an I/O error).
bool analyze(std::istream& input, std::size_t max_malformed, std::string& json) {
    logcore::Aggregator aggregator(max_malformed);
    std::string line;  // reused for every line, so reading does not allocate each time
    while (std::getline(input, line)) {
        aggregator.add_line(line);
    }
    if (input.bad()) {
        return false;
    }
    json = logcore::to_json(aggregator.stats());
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::size_t max_malformed = 10;
    std::string_view path;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help") {
            print_usage(std::cout);
            return 0;
        }
        if (arg == "--version") {
            std::cout << "logparse " << LOGPARSE_VERSION << '\n';
            return 0;
        }
        if (arg == "--max-malformed") {
            if (i + 1 >= argc || !parse_count(argv[i + 1], max_malformed)) {
                std::cerr << "logparse: --max-malformed needs a non-negative number\n";
                return 2;
            }
            ++i;
            continue;
        }
        if (!path.empty()) {
            std::cerr << "logparse: only one input file is supported\n";
            return 2;
        }
        path = arg;
    }

    if (path.empty()) {
        print_usage(std::cerr);
        return 2;
    }

    std::string json;
    bool ok = false;
    if (path == "-") {
        std::ios::sync_with_stdio(false);  // faster reads from std::cin
        ok = analyze(std::cin, max_malformed, json);
    } else {
        std::ifstream file{std::string(path)};
        if (!file) {
            std::cerr << "logparse: cannot open '" << path << "'\n";
            return 2;
        }
        ok = analyze(file, max_malformed, json);
    }

    if (!ok) {
        std::cerr << "logparse: error while reading the input\n";
        return 2;
    }
    std::cout << json << '\n';
    return 0;
}
