#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "game.auto_serial.h"

// private_other.cc も同じ生成ヘッダーを読む。2 つの翻訳単位にあっても
// リンクできることを確かめる。
game::Boss DoubleHpInOtherUnit(const game::Boss& boss);

// private のメンバーだけを持ち、デフォルトコンストラクタの無い型。
class Secret
{
	AUTO_SERIAL_CLASS(Secret)

public:
	explicit Secret(int value) : value_(value) {}

	int value() const { return value_; }

	bool operator==(const Secret&) const = default;

private:
	int value_ = 5;
};

template <>
struct auto_serial::Fields<Secret>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field(1, "value_", self.value_);
		visitor.Done();
	}
};

namespace
{

static_assert(!std::is_default_constructible_v<Secret>);

TEST(PrivateTest, GeneratedCodeReadsAndWritesPrivateMembers)
{
	const game::Boss doubled = DoubleHpInOtherUnit(game::Boss(21, 0.0f));
	EXPECT_EQ(doubled.hp(), 42);
}

TEST(PrivateTest, WritesPrivateMembers)
{
	const auto json = auto_serial::ToJson(Secret(5));
	ASSERT_TRUE(json.has_value());
	EXPECT_EQ(*json, R"({"value_":5})");
}

template <typename T>
void ExpectRoundTrip(const T& value)
{
	const auto bytes = auto_serial::Write(value);
	ASSERT_TRUE(bytes.has_value());
	const auto evolving = auto_serial::Read<T>(*bytes);
	ASSERT_TRUE(evolving.has_value());
	EXPECT_EQ(*evolving, value);

	const auto fixed_bytes = auto_serial::Write<auto_serial::Fixed>(value);
	ASSERT_TRUE(fixed_bytes.has_value());
	const auto fixed = auto_serial::Read<T, auto_serial::Fixed>(*fixed_bytes);
	ASSERT_TRUE(fixed.has_value());
	EXPECT_EQ(*fixed, value);

	const auto json = auto_serial::ToJson(value);
	ASSERT_TRUE(json.has_value());
	const auto from_json = auto_serial::FromJson<T>(*json);
	ASSERT_TRUE(from_json.has_value());
	EXPECT_EQ(*from_json, value);
}

TEST(PrivateTest, ReadsTypeWithoutDefaultConstructor)
{
	ExpectRoundTrip(Secret(7));
}

TEST(PrivateTest, ReadsContainersOfTypeWithoutDefaultConstructor)
{
	ExpectRoundTrip(std::vector<Secret>{Secret(1), Secret(2)});
	ExpectRoundTrip(std::optional<Secret>(Secret(3)));
	ExpectRoundTrip(std::map<std::string, Secret>{{"a", Secret(4)}});
	ExpectRoundTrip(std::variant<int, Secret>(Secret(6)));
	ExpectRoundTrip(std::pair<int, Secret>(1, Secret(8)));
}

}  // namespace
