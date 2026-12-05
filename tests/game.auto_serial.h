// 生成ツール (段階 3) ができるまで、ツールが書く予定のものを手で書いている。
#ifndef AUTO_SERIAL_TESTS_GAME_AUTO_SERIAL_H_
#define AUTO_SERIAL_TESTS_GAME_AUTO_SERIAL_H_

#include "auto_serial/auto_serial.h"
#include "game.h"

namespace auto_serial::internal
{
struct game_Boss_hp_
{
};
struct game_Boss_angle_
{
};
struct game_Boss_shots_
{
};
template struct Fill<game_Boss_hp_, &game::Boss::hp_>;
template struct Fill<game_Boss_angle_, &game::Boss::angle_>;
template struct Fill<game_Boss_shots_, &game::Boss::shots_>;
}  // namespace auto_serial::internal

template <>
struct auto_serial::Fields<game::Shot>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field("speed", self.speed);
		visitor.Field("color", self.color);
		visitor.Done();
	}
};
static_assert(auto_serial::internal::CountInitializers<game::Shot>() == 2);

template <>
struct auto_serial::Fields<game::Enemy>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field("name", self.name);
		visitor.Field("level", self.level);
		visitor.Done();
	}
};
static_assert(auto_serial::internal::CountInitializers<game::Enemy>() == 2);

template <>
struct auto_serial::Fields<game::Boss>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		using namespace auto_serial::internal;
		visitor.template Base<game::Enemy>(self);
		visitor.Field("hp_", self.*Get(Key<game_Boss_hp_>{}));
		visitor.Field("angle_", self.*Get(Key<game_Boss_angle_>{}));
		visitor.Field("shots_", self.*Get(Key<game_Boss_shots_>{}));
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<game::Everything>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field("flag", self.flag);
		visitor.Field("letter", self.letter);
		visitor.Field("tiny", self.tiny);
		visitor.Field("big", self.big);
		visitor.Field("huge", self.huge);
		visitor.Field("precise", self.precise);
		visitor.Field("text", self.text);
		visitor.Field("maybe", self.maybe);
		visitor.Field("maybe_text", self.maybe_text);
		visitor.Field("choice", self.choice);
		visitor.Field("fixed", self.fixed);
		visitor.Field("c_array", self.c_array);
		visitor.Field("pair", self.pair);
		visitor.Field("tuple", self.tuple);
		visitor.Field("table", self.table);
		visitor.Field("nested", self.nested);
		visitor.Field("bits", self.bits);
		visitor.Field("boss", self.boss);
		visitor.Done();
	}
};
static_assert(auto_serial::internal::CountInitializers<game::Everything>() ==
              17 + auto_serial::internal::kInitializerSlots<int[2]>);

template <>
struct auto_serial::Fields<game::Node>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field("value", self.value);
		visitor.Field("children", self.children);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<game::v1::Save>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field(1, "hp", self.hp);
		visitor.Field(2, "angle", self.angle);
		visitor.Field(3, "shots", self.shots);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<game::v2::Save>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field(1, "hp", self.hp);
		visitor.Field(3, "shots", self.shots);
		visitor.Field(4, "phase", self.phase);
		visitor.Done();
	}
};

#endif  // AUTO_SERIAL_TESTS_GAME_AUTO_SERIAL_H_
