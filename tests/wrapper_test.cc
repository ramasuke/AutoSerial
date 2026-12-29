#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "auto_serial/auto_serial.h"

// 値を 1 つ包む型と、それをメンバーに持つ型。生成ツールを通さず、Fields を
// 手で書く。
namespace wrap
{

// int を包む。既定のコンストラクタはない。
class Meter
{
public:
	explicit Meter(int raw) : raw_(raw) {}
	const int& raw() const { return raw_; }
	auto operator<=>(const Meter&) const = default;

private:
	int raw_;
};

// float を包む。中の値を値で返す。
class Speed
{
public:
	explicit Speed(float raw) : raw_(raw) {}
	float raw() const { return raw_; }
	bool operator==(const Speed&) const = default;

private:
	float raw_;
};

// std::string を包む。
class Name
{
public:
	explicit Name(std::string raw) : raw_(std::move(raw)) {}
	const std::string& raw() const { return raw_; }
	bool operator==(const Name&) const = default;

private:
	std::string raw_;
};

struct Position
{
	AUTO_SERIAL_CLASS(Position)
	Position() = default;
	Position(int x, int y) : x(x), y(y) {}

	int x = 0;
	int y = 0;

	bool operator==(const Position&) const = default;
};

// 印付きの型を包む。
class Spot
{
public:
	explicit Spot(Position raw) : raw_(raw) {}
	const Position& raw() const { return raw_; }
	bool operator==(const Spot&) const = default;

private:
	Position raw_;
};

// 包まない型と包む型。メンバーの名前と番号は同じで、型だけが違う。
struct Plain
{
	AUTO_SERIAL_CLASS(Plain)
	Plain() = default;

	int length = 0;
	float speed = 0.0f;
	std::string name;
	std::vector<int> lengths;
};

struct Wrapped
{
	AUTO_SERIAL_CLASS(Wrapped)
	Wrapped() = default;

	Meter length{0};
	Speed speed{0.0f};
	Name name{""};
	std::vector<Meter> lengths;

	bool operator==(const Wrapped&) const = default;
};

// 番号 1 が文字列の型。
struct Texty
{
	AUTO_SERIAL_CLASS(Texty)
	Texty() = default;

	std::string length;
};

struct Bag
{
	AUTO_SERIAL_CLASS(Bag)
	Bag() = default;

	std::vector<Meter> list;
	std::optional<Meter> maybe;
	std::map<Meter, int> table;
	Spot spot{Position{}};

	bool operator==(const Bag&) const = default;
};

// 同じ作りの包む型。concept でまとめて Wrapper を宣言する。
template <typename Tag, typename Value>
class Unit
{
public:
	using ValueType = Value;
	explicit Unit(Value value) : value_(std::move(value)) {}
	Value value() const { return value_; }
	bool operator==(const Unit&) const = default;

private:
	Value value_;
};

template <typename T>
inline constexpr bool kIsUnit = false;
template <typename Tag, typename Value>
inline constexpr bool kIsUnit<Unit<Tag, Value>> = true;

template <typename T>
concept AnyUnit = kIsUnit<T>;

using Hp = Unit<struct HpTag, int>;
using UserName = Unit<struct UserNameTag, std::string>;

}  // namespace wrap

template <>
struct auto_serial::Wrapper<wrap::Meter>
{
	using Inner = int;
	static const Inner& Get(const wrap::Meter& meter) { return meter.raw(); }
	static wrap::Meter From(Inner inner) { return wrap::Meter(inner); }
};

template <>
struct auto_serial::Wrapper<wrap::Speed>
{
	using Inner = float;
	static Inner Get(const wrap::Speed& speed) { return speed.raw(); }
	static wrap::Speed From(Inner inner) { return wrap::Speed(inner); }
};

template <>
struct auto_serial::Wrapper<wrap::Name>
{
	using Inner = std::string;
	static const Inner& Get(const wrap::Name& name) { return name.raw(); }
	static wrap::Name From(Inner inner) { return wrap::Name(std::move(inner)); }
};

template <>
struct auto_serial::Wrapper<wrap::Spot>
{
	using Inner = wrap::Position;
	static const Inner& Get(const wrap::Spot& spot) { return spot.raw(); }
	static wrap::Spot From(Inner inner) { return wrap::Spot(inner); }
};

template <wrap::AnyUnit T>
struct auto_serial::Wrapper<T>
{
	using Inner = typename T::ValueType;
	static Inner Get(const T& unit) { return unit.value(); }
	static T From(Inner inner) { return T(std::move(inner)); }
};

static_assert(auto_serial::Wrapped<wrap::Meter>);
static_assert(auto_serial::Wrapped<const wrap::Meter>);
static_assert(auto_serial::Wrapped<wrap::Hp>);
static_assert(!auto_serial::Wrapped<int>);
static_assert(!auto_serial::Wrapped<wrap::Position>);

template <>
struct auto_serial::Fields<wrap::Position>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field(1, "x", self.x);
		visitor.Field(2, "y", self.y);
		visitor.Done();
	}
};

#define AUTO_SERIAL_TEST_FOUR(Type)                                 \
	template <>                                                     \
	struct auto_serial::Fields<Type>                                \
	{                                                               \
		template <typename Visitor, typename Self>                  \
		static constexpr void Visit(Visitor&& visitor, Self&& self) \
		{                                                           \
			visitor.Field(1, "length", self.length);                \
			visitor.Field(2, "speed", self.speed);                  \
			visitor.Field(3, "name", self.name);                    \
			visitor.Field(4, "lengths", self.lengths);              \
			visitor.Done();                                         \
		}                                                           \
	};
AUTO_SERIAL_TEST_FOUR(wrap::Plain)
AUTO_SERIAL_TEST_FOUR(wrap::Wrapped)
#undef AUTO_SERIAL_TEST_FOUR

template <>
struct auto_serial::Fields<wrap::Texty>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field(1, "length", self.length);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<wrap::Bag>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.Field(1, "list", self.list);
		visitor.Field(2, "maybe", self.maybe);
		visitor.Field(3, "table", self.table);
		visitor.Field(4, "spot", self.spot);
		visitor.Done();
	}
};

namespace
{

using auto_serial::ErrorCode;
using auto_serial::Fixed;
using wrap::Meter;

wrap::Plain MakePlain()
{
	wrap::Plain plain;
	plain.length = -100;
	plain.speed = 1.5f;
	plain.name = "Golem";
	plain.lengths = {1, 2, 300};
	return plain;
}

wrap::Wrapped MakeWrapped()
{
	wrap::Wrapped wrapped;
	wrapped.length = Meter(-100);
	wrapped.speed = wrap::Speed(1.5f);
	wrapped.name = wrap::Name("Golem");
	wrapped.lengths = {Meter(1), Meter(2), Meter(300)};
	return wrapped;
}

wrap::Bag MakeBag()
{
	wrap::Bag bag;
	bag.list = {Meter(3), Meter(-4)};
	bag.maybe = Meter(5);
	bag.table = {{Meter(1), 10}, {Meter(2), 20}};
	bag.spot = wrap::Spot(wrap::Position(7, 8));
	return bag;
}

TEST(WrapperTest, RoundTripsInEveryFormat)
{
	const wrap::Wrapped wrapped = MakeWrapped();
	const wrap::Bag bag = MakeBag();

	const auto evolving = auto_serial::Write(wrapped);
	ASSERT_TRUE(evolving.has_value());
	const auto from_evolving = auto_serial::Read<wrap::Wrapped>(*evolving);
	ASSERT_TRUE(from_evolving.has_value())
	    << auto_serial::ToString(from_evolving.error());
	EXPECT_EQ(*from_evolving, wrapped);

	const auto fixed = auto_serial::Write<Fixed>(wrapped);
	ASSERT_TRUE(fixed.has_value());
	const auto from_fixed = auto_serial::Read<wrap::Wrapped, Fixed>(*fixed);
	ASSERT_TRUE(from_fixed.has_value())
	    << auto_serial::ToString(from_fixed.error());
	EXPECT_EQ(*from_fixed, wrapped);

	const auto json = auto_serial::ToJson(wrapped);
	ASSERT_TRUE(json.has_value());
	const auto from_json = auto_serial::FromJson<wrap::Wrapped>(*json);
	ASSERT_TRUE(from_json.has_value())
	    << auto_serial::ToString(from_json.error());
	EXPECT_EQ(*from_json, wrapped);

	const auto bag_evolving = auto_serial::Write(bag);
	ASSERT_TRUE(bag_evolving.has_value());
	const auto bag_from_evolving = auto_serial::Read<wrap::Bag>(*bag_evolving);
	ASSERT_TRUE(bag_from_evolving.has_value())
	    << auto_serial::ToString(bag_from_evolving.error());
	EXPECT_EQ(*bag_from_evolving, bag);

	const auto bag_fixed = auto_serial::Write<Fixed>(bag);
	ASSERT_TRUE(bag_fixed.has_value());
	const auto bag_from_fixed = auto_serial::Read<wrap::Bag, Fixed>(*bag_fixed);
	ASSERT_TRUE(bag_from_fixed.has_value())
	    << auto_serial::ToString(bag_from_fixed.error());
	EXPECT_EQ(*bag_from_fixed, bag);

	const auto bag_json = auto_serial::ToJson(bag);
	ASSERT_TRUE(bag_json.has_value());
	const auto bag_from_json = auto_serial::FromJson<wrap::Bag>(*bag_json);
	ASSERT_TRUE(bag_from_json.has_value())
	    << auto_serial::ToString(bag_from_json.error());
	EXPECT_EQ(*bag_from_json, bag);
}

TEST(WrapperTest, WritesTheSameBytesAsTheInnerType)
{
	const auto plain_evolving = auto_serial::Write(MakePlain());
	const auto wrapped_evolving = auto_serial::Write(MakeWrapped());
	ASSERT_TRUE(plain_evolving.has_value());
	ASSERT_TRUE(wrapped_evolving.has_value());
	EXPECT_EQ(*wrapped_evolving, *plain_evolving);

	// 形のハッシュも同じになる。
	const auto plain_fixed = auto_serial::Write<Fixed>(MakePlain());
	const auto wrapped_fixed = auto_serial::Write<Fixed>(MakeWrapped());
	ASSERT_TRUE(plain_fixed.has_value());
	ASSERT_TRUE(wrapped_fixed.has_value());
	EXPECT_EQ(*wrapped_fixed, *plain_fixed);
}

TEST(WrapperTest, WritesTheSameJsonAsTheInnerType)
{
	const auto plain = auto_serial::ToJson(MakePlain());
	const auto wrapped = auto_serial::ToJson(MakeWrapped());
	ASSERT_TRUE(plain.has_value());
	ASSERT_TRUE(wrapped.has_value());
	EXPECT_EQ(*wrapped, *plain);
}

TEST(WrapperTest, ReadsDataWrittenBeforeWrapping)
{
	const auto evolving = auto_serial::Write(MakePlain());
	ASSERT_TRUE(evolving.has_value());
	const auto from_evolving = auto_serial::Read<wrap::Wrapped>(*evolving);
	ASSERT_TRUE(from_evolving.has_value())
	    << auto_serial::ToString(from_evolving.error());
	EXPECT_EQ(*from_evolving, MakeWrapped());

	const auto fixed = auto_serial::Write<Fixed>(MakePlain());
	ASSERT_TRUE(fixed.has_value());
	const auto from_fixed = auto_serial::Read<wrap::Wrapped, Fixed>(*fixed);
	ASSERT_TRUE(from_fixed.has_value())
	    << auto_serial::ToString(from_fixed.error());
	EXPECT_EQ(*from_fixed, MakeWrapped());
}

TEST(WrapperTest, WorksAtTheTopLevel)
{
	const auto evolving = auto_serial::Write(Meter(1));
	ASSERT_TRUE(evolving.has_value());
	EXPECT_EQ(*evolving, *auto_serial::Write(1));
	const auto from_evolving = auto_serial::Read<Meter>(*evolving);
	ASSERT_TRUE(from_evolving.has_value());
	EXPECT_EQ(*from_evolving, Meter(1));

	const auto fixed = auto_serial::Write<Fixed>(Meter(1));
	ASSERT_TRUE(fixed.has_value());
	EXPECT_EQ(*fixed, *auto_serial::Write<Fixed>(1));
	const auto from_fixed = auto_serial::Read<Meter, Fixed>(*fixed);
	ASSERT_TRUE(from_fixed.has_value());
	EXPECT_EQ(*from_fixed, Meter(1));

	const auto json = auto_serial::ToJson(Meter(1));
	ASSERT_TRUE(json.has_value());
	EXPECT_EQ(*json, "1");
	const auto from_json = auto_serial::FromJson<Meter>("1");
	ASSERT_TRUE(from_json.has_value());
	EXPECT_EQ(*from_json, Meter(1));
}

TEST(WrapperTest, TakesPartialSpecializationsWithAConcept)
{
	const auto hp = auto_serial::Write(wrap::Hp(42));
	ASSERT_TRUE(hp.has_value());
	EXPECT_EQ(*hp, *auto_serial::Write(42));
	const auto loaded_hp = auto_serial::Read<wrap::Hp>(*hp);
	ASSERT_TRUE(loaded_hp.has_value());
	EXPECT_EQ(*loaded_hp, wrap::Hp(42));

	const std::vector<wrap::UserName> names = {wrap::UserName("a"),
	                                           wrap::UserName("b")};
	const auto json = auto_serial::ToJson(names);
	ASSERT_TRUE(json.has_value());
	EXPECT_EQ(*json, R"(["a","b"])");
	const auto loaded_names =
	    auto_serial::FromJson<std::vector<wrap::UserName>>(*json);
	ASSERT_TRUE(loaded_names.has_value());
	EXPECT_EQ(*loaded_names, names);
}

TEST(WrapperTest, KeepsMembersMissingFromTheData)
{
	wrap::Spot spot(wrap::Position(1, 2));
	const auto direct = auto_serial::FromJsonInto(R"({"x":5})", spot);
	ASSERT_TRUE(direct.has_value()) << auto_serial::ToString(direct.error());
	EXPECT_EQ(spot, wrap::Spot(wrap::Position(5, 2)));

	wrap::Bag bag = MakeBag();
	const auto member = auto_serial::FromJsonInto(R"({"spot":{"y":9}})", bag);
	ASSERT_TRUE(member.has_value()) << auto_serial::ToString(member.error());
	EXPECT_EQ(bag.spot, wrap::Spot(wrap::Position(7, 9)));
	EXPECT_EQ(bag.list, MakeBag().list);
}

TEST(WrapperTest, LeavesTheValueAloneWhenReadingFails)
{
	wrap::Wrapped wrapped = MakeWrapped();
	const auto json =
	    auto_serial::FromJsonInto(R"({"length":"long"})", wrapped);
	ASSERT_FALSE(json.has_value());
	EXPECT_EQ(json.error().code, ErrorCode::kTypeMismatch);
	EXPECT_EQ(json.error().path, "length");
	EXPECT_EQ(wrapped.length, Meter(-100));

	// 中の値は途中まで読めても、包む型には戻さない。
	wrap::Bag bag = MakeBag();
	const auto inside =
	    auto_serial::FromJsonInto(R"({"spot":{"x":1,"y":"bad"}})", bag);
	ASSERT_FALSE(inside.has_value());
	EXPECT_EQ(inside.error().path, "spot.y");
	EXPECT_EQ(bag.spot, wrap::Spot(wrap::Position(7, 8)));

	// 番号 1 に文字列を書いたデータは、int を包んだ型では読めない。
	wrap::Texty texty;
	texty.length = "long";
	const auto bytes = auto_serial::Write(texty);
	ASSERT_TRUE(bytes.has_value());
	const auto evolving = auto_serial::ReadInto(*bytes, wrapped);
	ASSERT_FALSE(evolving.has_value());
	EXPECT_EQ(evolving.error().code, ErrorCode::kTypeMismatch);
	EXPECT_EQ(evolving.error().path, "length");
	EXPECT_EQ(wrapped.length, Meter(-100));
}

}  // namespace
