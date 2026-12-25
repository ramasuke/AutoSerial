#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "game.auto_serial.h"

namespace
{

using auto_serial::ErrorCode;

TEST(JsonTest, WritesBaseUnderItsName)
{
	game::Boss boss(42, 1.5f);
	boss.name = "Golem";
	boss.level = 7;
	boss.shots() = {{3.0f, game::Color::kBlue}};
	const auto json = auto_serial::ToJson(boss);
	ASSERT_TRUE(json.has_value());
	EXPECT_EQ(*json, R"({"Enemy":{"name":"Golem","level":7},"hp_":42,"angle_":1.5,)"
	                 R"("shots_":[{"speed":3,"color":2}]})");
}

TEST(JsonTest, KeepsMembersWithTheSameNameAsABaseMemberApart)
{
	game::NamedBoss boss;
	boss.Enemy::name = "base";
	boss.level = 3;
	boss.name = "derived";
	const auto json = auto_serial::ToJson(boss);
	ASSERT_TRUE(json.has_value());
	EXPECT_EQ(*json,
	          R"({"Enemy":{"name":"base","level":3},"name":"derived"})");
	const auto loaded = auto_serial::FromJson<game::NamedBoss>(*json);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->Enemy::name, "base");
	EXPECT_EQ(loaded->name, "derived");
	EXPECT_EQ(*loaded, boss);
}

TEST(JsonTest, KeepsTheBaseWhenItsKeyIsMissing)
{
	game::Boss boss(1, 0.0f);
	boss.name = "kept";
	const auto result = auto_serial::FromJsonInto(R"({"hp_":9})", boss);
	ASSERT_TRUE(result.has_value()) << auto_serial::ToString(result.error());
	EXPECT_EQ(boss.name, "kept");
	EXPECT_EQ(boss.hp(), 9);
}

TEST(JsonTest, ReportsBaseErrorsWithPath)
{
	const auto not_object =
	    auto_serial::FromJson<game::Boss>(R"({"Enemy":[1]})");
	ASSERT_FALSE(not_object.has_value());
	EXPECT_EQ(not_object.error().code, ErrorCode::kTypeMismatch);
	EXPECT_EQ(not_object.error().path, "Enemy");

	const auto inside =
	    auto_serial::FromJson<game::Boss>(R"({"Enemy":{"level":"x"}})");
	ASSERT_FALSE(inside.has_value());
	EXPECT_EQ(inside.error().path, "Enemy.level");
}

TEST(JsonTest, RoundTripsStandardTypes)
{
	game::Everything value;
	value.flag = true;
	value.letter = 'q';
	value.big = INT64_MIN;
	value.huge = UINT64_MAX;
	value.precise = 0.1;
	value.text = "改行\nタブ\t\"引用\" \\ \x01";
	value.maybe = 3;
	value.choice = game::Shot{1.25f, game::Color::kGreen};
	value.fixed = {4, 5, 6};
	value.c_array[1] = 2;
	value.pair = {1, "one"};
	value.tuple = {false, -2.5f, "t"};
	value.table = {{"k", 9}};
	value.nested = {{1}, {}};
	value.bits = {false, true};
	value.boss = game::Boss(5, 0.5f);
	const auto json = auto_serial::ToJson(value);
	ASSERT_TRUE(json.has_value());
	const auto loaded = auto_serial::FromJson<game::Everything>(*json);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, value);
}

TEST(JsonTest, KeepsDefaultsForMissingKeysAndSkipsUnknownKeys)
{
	const auto loaded = auto_serial::FromJson<game::v2::Save>(
	    R"({ "hp": 8, "angle": 1.0, "unknown": {"a": [1, 2]} })");
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->hp, 8);
	EXPECT_EQ(loaded->phase, "start");
}

TEST(JsonTest, ReadsEscapesAndSurrogatePairs)
{
	// あ (U+3042)、U+1F600 をサロゲートの対で、エスケープした /。
	const auto loaded =
	    auto_serial::FromJson<std::string>("\"\\u3042\\ud83d\\ude00\\/\"");
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, "\xE3\x81\x82\xF0\x9F\x98\x80/");
}

TEST(JsonTest, ReportsTypeMismatchWithPath)
{
	const auto loaded = auto_serial::FromJson<game::Boss>(
	    R"({"shots_":[{"speed":1},{"speed":"fast"}]})");
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kTypeMismatch);
	EXPECT_EQ(loaded.error().path, "shots_[1].speed");
	EXPECT_EQ(auto_serial::ToString(loaded.error()),
	          "shots_[1].speed: type mismatch");
}

TEST(JsonTest, ReportsOutOfRangeAndFractionForIntegers)
{
	EXPECT_EQ(auto_serial::FromJson<std::int8_t>("200").error().code,
	          ErrorCode::kBadValue);
	EXPECT_EQ(auto_serial::FromJson<int>("1.5").error().code,
	          ErrorCode::kBadValue);
}

TEST(JsonTest, ReportsSyntaxErrorsWithOffset)
{
	const auto loaded = auto_serial::FromJson<game::Shot>(R"({"speed": 1,})");
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kSyntax);
	EXPECT_EQ(loaded.error().detail, "at byte 12");

	EXPECT_EQ(auto_serial::FromJson<int>("01").error().code,
	          ErrorCode::kSyntax);
	EXPECT_EQ(auto_serial::FromJson<int>("1 2").error().code,
	          ErrorCode::kTrailingData);
	EXPECT_EQ(auto_serial::FromJson<std::string>("\"abc").error().code,
	          ErrorCode::kUnexpectedEnd);
}

TEST(JsonTest, RejectsNaN)
{
	const auto json = auto_serial::ToJson(
	    game::Shot{std::numeric_limits<float>::quiet_NaN(), game::Color::kRed});
	ASSERT_FALSE(json.has_value());
	EXPECT_EQ(json.error().code, ErrorCode::kNotRepresentable);
	EXPECT_EQ(json.error().path, "speed");
}

TEST(JsonTest, StopsAtDeepNesting)
{
	const std::string deep = std::string(1000, '[') + std::string(1000, ']');
	const auto loaded = auto_serial::FromJson<std::vector<int>>(deep);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kBadLength);
}

}  // namespace
