#include <gtest/gtest.h>

#include <string>

#include "logcore/parser.hpp"

using logcore::Level;
using logcore::is_valid_timestamp;
using logcore::parse_line;

TEST(ParseLine, ParsesAWellFormedLine) {
    const auto entry = parse_line("2026-11-30T10:15:32Z INFO auth Login succeeded user=42");
    ASSERT_TRUE(entry.has_value());
    EXPECT_EQ(entry->timestamp, "2026-11-30T10:15:32Z");
    EXPECT_EQ(entry->level, Level::Info);
    EXPECT_EQ(entry->service, "auth");
    EXPECT_EQ(entry->message, "Login succeeded user=42");
}

TEST(ParseLine, AcceptsEveryLevel) {
    EXPECT_EQ(parse_line("2026-01-01T00:00:00Z DEBUG svc m")->level, Level::Debug);
    EXPECT_EQ(parse_line("2026-01-01T00:00:00Z INFO svc m")->level, Level::Info);
    EXPECT_EQ(parse_line("2026-01-01T00:00:00Z WARN svc m")->level, Level::Warn);
    EXPECT_EQ(parse_line("2026-01-01T00:00:00Z ERROR svc m")->level, Level::Error);
}

TEST(ParseLine, KeepsSpacesAndSymbolsInTheMessage) {
    const auto entry = parse_line("2026-01-01T00:00:00Z WARN db  two  spaces, \"quotes\" and = signs");
    ASSERT_TRUE(entry.has_value());
    EXPECT_EQ(entry->message, " two  spaces, \"quotes\" and = signs");
}

TEST(ParseLine, IgnoresATrailingCarriageReturn) {
    const auto entry = parse_line("2026-01-01T00:00:00Z INFO web started\r");
    ASSERT_TRUE(entry.has_value());
    EXPECT_EQ(entry->message, "started");
}

TEST(ParseLine, EntryPointsIntoTheOriginalBuffer) {
    const std::string line = "2026-01-01T00:00:00Z INFO web started";
    const auto entry = parse_line(line);
    ASSERT_TRUE(entry.has_value());
    // No copy was made: the view starts inside `line`.
    EXPECT_GE(entry->message.data(), line.data());
    EXPECT_LT(entry->message.data(), line.data() + line.size());
}

TEST(ParseLine, RejectsEmptyAndTooShortLines) {
    EXPECT_FALSE(parse_line("").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO web").has_value());
}

TEST(ParseLine, RejectsAnEmptyMessage) {
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO web ").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO web \r").has_value());
}

TEST(ParseLine, RejectsUnknownOrLowerCaseLevels) {
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z info web m").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z FATAL web m").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z  web m").has_value());
}

TEST(ParseLine, RejectsExtraSpacesBetweenFields) {
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z  INFO web m").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO  web m").has_value());
}

TEST(ParseLine, ValidatesServiceNames) {
    EXPECT_TRUE(parse_line("2026-01-01T00:00:00Z INFO my-service_v2.1 m").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO bad\"name m").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO bad/name m").has_value());
    EXPECT_FALSE(parse_line("2026-01-01T00:00:00Z INFO " + std::string(65, 'a') + " m").has_value());
    EXPECT_TRUE(parse_line("2026-01-01T00:00:00Z INFO " + std::string(64, 'a') + " m").has_value());
}

TEST(Timestamp, AcceptsValidTimes) {
    EXPECT_TRUE(is_valid_timestamp("2026-11-30T10:15:32Z"));
    EXPECT_TRUE(is_valid_timestamp("2026-01-01T00:00:00Z"));
    EXPECT_TRUE(is_valid_timestamp("2026-12-31T23:59:59Z"));
}

TEST(Timestamp, RejectsWrongShape) {
    EXPECT_FALSE(is_valid_timestamp(""));
    EXPECT_FALSE(is_valid_timestamp("2026-11-30 10:15:32Z"));   // space instead of T
    EXPECT_FALSE(is_valid_timestamp("2026-11-30T10:15:32"));    // missing Z
    EXPECT_FALSE(is_valid_timestamp("2026-11-30T10:15:32+01:00"));
    EXPECT_FALSE(is_valid_timestamp("26-11-30T10:15:32Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-1a-30T10:15:32Z"));   // letter where a digit belongs
}

TEST(Timestamp, RejectsOutOfRangeValues) {
    EXPECT_FALSE(is_valid_timestamp("2026-00-10T10:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-13-10T10:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-05-00T10:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-05-32T10:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-05-10T24:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-05-10T10:60:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-05-10T10:00:60Z"));
}

TEST(Timestamp, HandlesMonthLengthsAndLeapYears) {
    EXPECT_TRUE(is_valid_timestamp("2026-04-30T00:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-04-31T00:00:00Z"));
    EXPECT_FALSE(is_valid_timestamp("2026-02-29T00:00:00Z"));  // 2026 is not a leap year
    EXPECT_TRUE(is_valid_timestamp("2028-02-29T00:00:00Z"));   // divisible by 4
    EXPECT_FALSE(is_valid_timestamp("2100-02-29T00:00:00Z"));  // divisible by 100, not by 400
    EXPECT_TRUE(is_valid_timestamp("2000-02-29T00:00:00Z"));   // divisible by 400
}
