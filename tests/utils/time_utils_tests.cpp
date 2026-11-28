#include <gtest/gtest.h>
#include <ctime>

#include "../../src/utils/own_utils.h"

namespace {
std::chrono::system_clock::time_point localTime(int year, int month, int day, int hour, int minute, int second) {
    std::tm tm{};
    tm.tm_year  = year - 1900;
    tm.tm_mon   = month - 1;
    tm.tm_mday  = day;
    tm.tm_hour  = hour;
    tm.tm_min   = minute;
    tm.tm_sec   = second;
    tm.tm_isdst = -1;
    return std::chrono::system_clock::from_time_t(std::mktime(&tm));
}
}  // namespace

TEST(TimeUtilsTest, TimestampToString_AllFormats) {
    const auto timestamp = localTime(2026, 11, 28, 15, 4, 5);

    EXPECT_EQ(TimeUtils::timestampToString(timestamp), "15:04:05");
    EXPECT_EQ(TimeUtils::timestampToString(timestamp, TimeUtils::Format::DATE_TIME), "2026-11-28 15:04:05");
    EXPECT_EQ(TimeUtils::timestampToString(timestamp, TimeUtils::Format::FILE_NAME), "2026-11-28_15-04-05");
}
