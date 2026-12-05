#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "game.auto_serial.h"

namespace
{

using auto_serial::ErrorCode;
using auto_serial::Fixed;

game::Boss MakeBoss()
{
	game::Boss boss(42, 1.5f);
	boss.name = "Golem";
	boss.level = 7;
	boss.shots() = {{3.0f, game::Color::kBlue}, {4.5f, game::Color::kGreen}};
	return boss;
}

game::Everything MakeEverything()
{
	game::Everything value;
	value.flag = true;
	value.letter = 'z';
	value.tiny = -5;
	value.big = -1234567890123;
	value.huge = 0xFFFFFFFFFFFFFFFFull;
	value.precise = 3.141592653589793;
	value.text = "日本語と \"quote\"\n";
	value.maybe = 9;
	value.choice = game::Shot{2.0f, game::Color::kGreen};
	value.fixed = {1, 2, 3};
	value.c_array[0] = 10;
	value.c_array[1] = 20;
	value.pair = {5, "five"};
	value.tuple = {true, 0.25f, "t"};
	value.table = {{"a", 1}, {"b", 2}};
	value.nested = {{1, 2}, {}, {3}};
	value.bits = {true, false, true};
	value.boss = MakeBoss();
	return value;
}

TEST(FixedTest, RoundTripsPrivateMembersAndBase)
{
	const game::Boss boss = MakeBoss();
	const auto bytes = auto_serial::Write<Fixed>(boss);
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<game::Boss, Fixed>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, boss);
	EXPECT_EQ(loaded->hp(), 42);
	EXPECT_EQ(loaded->name, "Golem");
}

TEST(FixedTest, RoundTripsStandardTypes)
{
	const game::Everything value = MakeEverything();
	const auto bytes = auto_serial::Write<Fixed>(value);
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<game::Everything, Fixed>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, value);
}

TEST(FixedTest, RoundTripsRecursiveType)
{
	game::Node root{1, {{2, {}}, {3, {{4, {}}}}}};
	const auto bytes = auto_serial::Write<Fixed>(root);
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<game::Node, Fixed>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, root);
}

TEST(FixedTest, WritesOnlyValuesAfterTheShape)
{
	const game::Shot shot{1.0f, game::Color::kBlue};
	const auto bytes = auto_serial::Write<Fixed>(shot);
	ASSERT_TRUE(bytes.has_value());
	// ハッシュ 8 バイト + float 4 バイト + enum 1 バイト。
	EXPECT_EQ(bytes->size(), 8u + 4u + 1u);
}

TEST(FixedTest, RejectsAnotherTypeShape)
{
	const auto bytes = auto_serial::Write<Fixed>(game::Shot{});
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<game::Enemy, Fixed>(*bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kShapeMismatch);
}

TEST(FixedTest, ReportsTruncatedDataWithPath)
{
	auto bytes = auto_serial::Write<Fixed>(MakeBoss());
	ASSERT_TRUE(bytes.has_value());
	// 最後の弾の color を切り落とす。
	bytes->pop_back();
	const auto loaded = auto_serial::Read<game::Boss, Fixed>(*bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kUnexpectedEnd);
	EXPECT_EQ(loaded.error().path, "shots_[1].color");
}

TEST(FixedTest, ReportsTrailingData)
{
	auto bytes = auto_serial::Write<Fixed>(game::Shot{});
	ASSERT_TRUE(bytes.has_value());
	bytes->push_back(std::byte{0});
	const auto loaded = auto_serial::Read<game::Shot, Fixed>(*bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kTrailingData);
}

TEST(FixedTest, RejectsHugeCount)
{
	auto bytes = auto_serial::Write<Fixed>(std::vector<int>{1});
	ASSERT_TRUE(bytes.has_value());
	// 要素の数を、残りのバイトより大きくする。
	(*bytes)[8] = std::byte{0x7F};
	const auto loaded = auto_serial::Read<std::vector<int>, Fixed>(*bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kBadLength);
}

}  // namespace
