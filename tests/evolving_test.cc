#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "game.auto_serial.h"

namespace
{

using auto_serial::ErrorCode;

TEST(EvolvingTest, RoundTripsBossAndEverything)
{
	game::Boss boss(42, 1.5f);
	boss.name = "Golem";
	boss.shots() = {{3.0f, game::Color::kBlue}};
	const auto boss_bytes = auto_serial::Write(boss);
	ASSERT_TRUE(boss_bytes.has_value());
	const auto loaded_boss = auto_serial::Read<game::Boss>(*boss_bytes);
	ASSERT_TRUE(loaded_boss.has_value())
	    << auto_serial::ToString(loaded_boss.error());
	EXPECT_EQ(*loaded_boss, boss);

	game::Everything value;
	value.tiny = -128;
	value.big = INT64_MIN;
	value.huge = UINT64_MAX;
	value.maybe_text = "";
	value.choice = std::string("text");
	value.table = {{"x", -1}};
	value.nested = {{}, {7}};
	value.boss = boss;
	const auto bytes = auto_serial::Write(value);
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<game::Everything>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, value);
}

TEST(EvolvingTest, NewProgramReadsOldData)
{
	game::v1::Save old_save;
	old_save.hp = 30;
	old_save.angle = 2.0f;
	old_save.shots = {{1.0f, game::Color::kGreen}};
	const auto bytes = auto_serial::Write(old_save);
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<game::v2::Save>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->hp, 30);
	EXPECT_EQ(loaded->shots, old_save.shots);
	// 古いデータにない番号は初期値のまま。
	EXPECT_EQ(loaded->phase, "start");
}

TEST(EvolvingTest, OldProgramReadsNewData)
{
	game::v2::Save new_save;
	new_save.hp = 12;
	new_save.phase = "boss";
	const auto bytes = auto_serial::Write(new_save);
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<game::v1::Save>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->hp, 12);
	EXPECT_EQ(loaded->angle, 0.0f);
}

TEST(EvolvingTest, ReportsTypeMismatchWithPath)
{
	// 番号 1 (hp) に文字列を書いた Save を作る。
	std::vector<std::byte> bytes;
	std::vector<std::byte> payload;
	{
		auto_serial::internal::EvolvingWriter inner(payload);
		inner.Key(1, auto_serial::internal::WireType::kBytes);
		inner.Value(std::string("not a number"));
	}
	// 外側の長さを付ける。
	auto_serial::internal::ByteOutput(bytes).PutVarint(payload.size());
	bytes.insert(bytes.end(), payload.begin(), payload.end());

	const auto loaded = auto_serial::Read<game::v2::Save>(bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kTypeMismatch);
	EXPECT_EQ(loaded.error().path, "hp");
}

TEST(EvolvingTest, ReportsOutOfRangeInteger)
{
	const auto bytes = auto_serial::Write(std::int64_t{300});
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<std::int8_t>(*bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kBadValue);
}

TEST(EvolvingTest, ReportsTruncatedData)
{
	game::v1::Save save;
	save.shots = {{1.0f, game::Color::kBlue}};
	auto bytes = auto_serial::Write(save);
	ASSERT_TRUE(bytes.has_value());
	bytes->pop_back();
	const auto loaded = auto_serial::Read<game::v1::Save>(*bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kBadLength);
}

TEST(EvolvingTest, LongPayloadGetsMultiByteLength)
{
	game::Enemy enemy;
	enemy.name.assign(1000, 'x');
	const auto bytes = auto_serial::Write(enemy);
	ASSERT_TRUE(bytes.has_value());
	const auto loaded = auto_serial::Read<game::Enemy>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(*loaded, enemy);
}

}  // namespace
