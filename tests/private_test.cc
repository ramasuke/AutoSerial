#include <gtest/gtest.h>

#include "game.auto_serial.h"

// private_other.cc も同じ生成ヘッダーを読む。明示的なインスタンス化が
// 2 つの翻訳単位にあってもリンクできることを確かめる。
game::Boss DoubleHpInOtherUnit(const game::Boss& boss);

namespace
{

TEST(PrivateTest, GeneratedCodeReadsAndWritesPrivateMembers)
{
	const game::Boss doubled = DoubleHpInOtherUnit(game::Boss(21, 0.0f));
	EXPECT_EQ(doubled.hp(), 42);
}

// friend の逃げ道を使う型。
class Secret
{
public:
	int value() const { return value_; }

private:
	AUTO_SERIAL_FRIEND(Secret);
	int value_ = 5;
};

}  // namespace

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

TEST(PrivateTest, FriendMacroWorks)
{
	const auto json = auto_serial::ToJson(Secret{});
	ASSERT_TRUE(json.has_value());
	EXPECT_EQ(*json, R"({"value_":5})");
}

}  // namespace
