#include <gtest/gtest.h>

#include <string>

#include "logcore/stats.hpp"

using logcore::Aggregator;
using logcore::Level;
using logcore::Stats;
using logcore::to_json;

namespace {

constexpr auto kLevelIndex = [](Level level) { return static_cast<std::size_t>(level); };

}  // namespace

TEST(Aggregator, StartsEmpty) {
    Aggregator aggregator;
    const Stats& stats = aggregator.stats();
    EXPECT_EQ(stats.total_lines, 0u);
    EXPECT_EQ(stats.parsed_lines, 0u);
    EXPECT_EQ(stats.malformed_lines, 0u);
    EXPECT_TRUE(stats.by_service.empty());
    EXPECT_TRUE(stats.first_timestamp.empty());
}

TEST(Aggregator, CountsLevelsAndServices) {
    Aggregator aggregator;
    aggregator.add_line("2026-11-30T10:00:00Z INFO auth login ok");
    aggregator.add_line("2026-11-30T10:00:01Z ERROR auth login failed");
    aggregator.add_line("2026-11-30T10:00:02Z ERROR db timeout");
    aggregator.add_line("2026-11-30T10:00:03Z WARN db slow query");
    aggregator.add_line("2026-11-30T10:00:04Z DEBUG auth token refreshed");

    const Stats& stats = aggregator.stats();
    EXPECT_EQ(stats.total_lines, 5u);
    EXPECT_EQ(stats.parsed_lines, 5u);
    EXPECT_EQ(stats.malformed_lines, 0u);
    EXPECT_EQ(stats.by_level[kLevelIndex(Level::Debug)], 1u);
    EXPECT_EQ(stats.by_level[kLevelIndex(Level::Info)], 1u);
    EXPECT_EQ(stats.by_level[kLevelIndex(Level::Warn)], 1u);
    EXPECT_EQ(stats.by_level[kLevelIndex(Level::Error)], 2u);

    ASSERT_EQ(stats.by_service.size(), 2u);
    EXPECT_EQ(stats.by_service.at("auth").total, 3u);
    EXPECT_EQ(stats.by_service.at("auth").errors, 1u);
    EXPECT_EQ(stats.by_service.at("db").total, 2u);
    EXPECT_EQ(stats.by_service.at("db").errors, 1u);
}

TEST(Aggregator, TracksFirstAndLastTimestampEvenWhenOutOfOrder) {
    Aggregator aggregator;
    aggregator.add_line("2026-11-30T10:00:05Z INFO a m");
    aggregator.add_line("2026-11-30T09:59:00Z INFO a m");
    aggregator.add_line("2026-12-01T00:00:00Z INFO a m");
    aggregator.add_line("2026-11-30T12:00:00Z INFO a m");
    EXPECT_EQ(aggregator.stats().first_timestamp, "2026-11-30T09:59:00Z");
    EXPECT_EQ(aggregator.stats().last_timestamp, "2026-12-01T00:00:00Z");
}

TEST(Aggregator, CountsMalformedLinesAndRecordsTheirNumbers) {
    Aggregator aggregator;
    aggregator.add_line("2026-11-30T10:00:00Z INFO a ok");
    aggregator.add_line("this is not a log line");
    aggregator.add_line("2026-13-30T10:00:00Z INFO a bad month");
    aggregator.add_line("2026-11-30T10:00:03Z INFO a ok");

    const Stats& stats = aggregator.stats();
    EXPECT_EQ(stats.total_lines, 4u);
    EXPECT_EQ(stats.parsed_lines, 2u);
    EXPECT_EQ(stats.malformed_lines, 2u);
    EXPECT_EQ(stats.malformed_line_numbers, (std::vector<std::size_t>{2, 3}));
}

TEST(Aggregator, BlankLinesAreSkippedButStillCountForLineNumbers) {
    Aggregator aggregator;
    aggregator.add_line("2026-11-30T10:00:00Z INFO a ok");  // line 1
    aggregator.add_line("");                                // line 2, blank
    aggregator.add_line("   \r");                           // line 3, blank
    aggregator.add_line("garbage");                         // line 4

    const Stats& stats = aggregator.stats();
    EXPECT_EQ(stats.total_lines, 2u);  // blank lines are not counted
    EXPECT_EQ(stats.malformed_lines, 1u);
    EXPECT_EQ(stats.malformed_line_numbers, (std::vector<std::size_t>{4}));
}

TEST(Aggregator, CapsTheNumberOfMalformedLineNumbers) {
    Aggregator aggregator(3);
    for (int i = 0; i < 10; ++i) {
        aggregator.add_line("garbage");
    }
    EXPECT_EQ(aggregator.stats().malformed_lines, 10u);  // all are counted...
    EXPECT_EQ(aggregator.stats().malformed_line_numbers, (std::vector<std::size_t>{1, 2, 3}));  // ...few are listed
}

TEST(ToJson, EmptyStats) {
    const Aggregator aggregator;
    EXPECT_EQ(to_json(aggregator.stats()),
              "{\"total_lines\":0,\"parsed_lines\":0,\"malformed_lines\":0,"
              "\"by_level\":{\"DEBUG\":0,\"INFO\":0,\"WARN\":0,\"ERROR\":0},"
              "\"by_service\":{},\"first_timestamp\":null,\"last_timestamp\":null,"
              "\"malformed_line_numbers\":[]}");
}

TEST(ToJson, FullExample) {
    Aggregator aggregator;
    aggregator.add_line("2026-11-30T10:00:00Z INFO auth login ok");
    aggregator.add_line("2026-11-30T10:00:05Z ERROR db timeout");
    aggregator.add_line("nonsense");
    EXPECT_EQ(to_json(aggregator.stats()),
              "{\"total_lines\":3,\"parsed_lines\":2,\"malformed_lines\":1,"
              "\"by_level\":{\"DEBUG\":0,\"INFO\":1,\"WARN\":0,\"ERROR\":1},"
              "\"by_service\":{\"auth\":{\"total\":1,\"errors\":0},\"db\":{\"total\":1,\"errors\":1}},"
              "\"first_timestamp\":\"2026-11-30T10:00:00Z\",\"last_timestamp\":\"2026-11-30T10:00:05Z\","
              "\"malformed_line_numbers\":[3]}");
}
