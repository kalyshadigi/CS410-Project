//tests/test_ids.cpp
//Item ID helpers: parsing, formatting, ranges and platforms.
#include <gtest/gtest.h>

#include "IdUtils.h"

TEST(IdUtilsTest, ParsesAndFormatsCopyIds) {
    auto c = ids::parseCopyId("32005-2");
    ASSERT_TRUE(c.has_value());
    EXPECT_EQ(c->base, 32005);
    EXPECT_EQ(c->copy, 2);
    EXPECT_EQ(ids::formatCopyId(32005, 2), "32005-2");
}

TEST(IdUtilsTest, RejectsBadCopyIds) {
    EXPECT_FALSE(ids::parseCopyId("32005").has_value());     // no copy number
    EXPECT_FALSE(ids::parseCopyId("32005-0").has_value());
    EXPECT_FALSE(ids::parseCopyId("abc-1").has_value());
    EXPECT_FALSE(ids::parseCopyId("30001-1").has_value());   // platform 0 is not valid
    EXPECT_FALSE(ids::parseCopyId("10000-1").has_value());
    EXPECT_FALSE(ids::parseCopyId("-1").has_value());
}

TEST(IdUtilsTest, ParseAnyIdAcceptsBothForms) {
    auto plain = ids::parseAnyId("10002");
    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(plain->base, 10002);
    EXPECT_EQ(plain->copy, 0);
    auto copy = ids::parseAnyId("10001-3");
    ASSERT_TRUE(copy.has_value());
    EXPECT_EQ(copy->copy, 3);
    EXPECT_FALSE(ids::parseAnyId("nonexistent-id").has_value());
}

TEST(IdUtilsTest, RangesAndPrefixes) {
    int low = 0, high = 0;
    ASSERT_TRUE(ids::rangeFor(1, low, high));
    EXPECT_EQ(low, 10001);
    EXPECT_EQ(high, 19999);
    ASSERT_TRUE(ids::rangeFor(32, low, high));
    EXPECT_EQ(low, 32001);
    EXPECT_EQ(high, 32999);
    EXPECT_FALSE(ids::rangeFor(30, low, high));
    EXPECT_EQ(ids::prefixOf(36004), 36);
    EXPECT_EQ(ids::prefixOf(20013), 2);
}

TEST(IdUtilsTest, PlatformNamesMapToNumbers) {
    EXPECT_EQ(ids::platformFromName("PS4"), ids::PS4);
    EXPECT_EQ(ids::platformFromName("Xbox Series X"), ids::XBOX_SERIES);
    EXPECT_EQ(ids::platformFromName("Switch"), ids::SWITCH);
    EXPECT_EQ(ids::platformFromName("Switch 2"), ids::SWITCH2);
    EXPECT_EQ(ids::platformFromName("Dreamcast"), ids::OTHER);
}