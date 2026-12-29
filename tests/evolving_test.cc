#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "game.auto_serial.h"

// 基底クラスを入れ替えた型の、古い版と新しい版。生成ツールを通さず、
// 生成物と同じ形を手で書く。
namespace bases
{

struct A
{
	AUTO_SERIAL_CLASS(A)
	A() = default;
	int a = 0;
};

struct B
{
	AUTO_SERIAL_CLASS(B)
	B() = default;
	int b = 0;
};

struct X
{
	AUTO_SERIAL_CLASS(X)
	X() = default;
	int x = 0;
};

// 古い版。
struct AB : A, B
{
	AUTO_SERIAL_CLASS(AB)
	AB() = default;
	int own = 0;
};

// 並び替えた版。
struct BA : B, A
{
	AUTO_SERIAL_CLASS(BA)
	BA() = default;
	int own = 0;
};

// 前の基底 A を外した版。
struct OnlyB : B
{
	AUTO_SERIAL_CLASS(OnlyB)
	OnlyB() = default;
	int own = 0;
};

// 基底を X に差し替えた版。
struct Swapped : X
{
	AUTO_SERIAL_CLASS(Swapped)
	Swapped() = default;
	int own = 0;
};

// 前に基底 X を足した版。
struct XAB : X, A, B
{
	AUTO_SERIAL_CLASS(XAB)
	XAB() = default;
	int own = 0;
};

}  // namespace bases

// メンバーの型を変えた型の、古い版と新しい版。
namespace retyped
{

struct Old
{
	AUTO_SERIAL_CLASS(Old)
	Old() = default;
	int count = 0;
	int wide = 0;
	std::string label;
	std::vector<int> list;
	int kept = 0;
};

struct New
{
	AUTO_SERIAL_CLASS(New)
	New() = default;
	// 符号の有無を変えた。
	unsigned count = 5;
	// 同じ符号のまま広げた。
	std::int64_t wide = 0;
	// 同じ種類 (bytes) の、別の型に変えた。
	std::vector<int> label = {9};
	// 要素の型を変えた。
	std::vector<std::string> list = {"default"};
	int kept = 0;
};

}  // namespace retyped

#define AUTO_SERIAL_TEST_RETYPED(Type)                              \
	template <>                                                     \
	struct auto_serial::Fields<Type>                                \
	{                                                               \
		template <typename Visitor, typename Self>                  \
		static constexpr void Visit(Visitor&& visitor, Self&& self) \
		{                                                           \
			visitor.Field("count", self.count);                     \
			visitor.Field("wide", self.wide);                       \
			visitor.Field("label", self.label);                     \
			visitor.Field("list", self.list);                       \
			visitor.Field("kept", self.kept);                       \
			visitor.Done();                                         \
		}                                                           \
	};
AUTO_SERIAL_TEST_RETYPED(retyped::Old)
AUTO_SERIAL_TEST_RETYPED(retyped::New)
#undef AUTO_SERIAL_TEST_RETYPED

#define AUTO_SERIAL_TEST_LEAF(Type, member)                         \
	template <>                                                     \
	struct auto_serial::Fields<Type>                                \
	{                                                               \
		template <typename Visitor, typename Self>                  \
		static constexpr void Visit(Visitor&& visitor, Self&& self) \
		{                                                           \
			visitor.Field(#member, self.member);                    \
			visitor.Done();                                         \
		}                                                           \
	};
AUTO_SERIAL_TEST_LEAF(bases::A, a)
AUTO_SERIAL_TEST_LEAF(bases::B, b)
AUTO_SERIAL_TEST_LEAF(bases::X, x)
#undef AUTO_SERIAL_TEST_LEAF

template <>
struct auto_serial::Fields<bases::AB>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.template Base<bases::A>("A", self);
		visitor.template Base<bases::B>("B", self);
		visitor.Field("own", self.own);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<bases::BA>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.template Base<bases::B>("B", self);
		visitor.template Base<bases::A>("A", self);
		visitor.Field("own", self.own);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<bases::OnlyB>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.template Base<bases::B>("B", self);
		visitor.Field("own", self.own);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<bases::Swapped>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.template Base<bases::X>("X", self);
		visitor.Field("own", self.own);
		visitor.Done();
	}
};

template <>
struct auto_serial::Fields<bases::XAB>
{
	template <typename Visitor, typename Self>
	static constexpr void Visit(Visitor&& visitor, Self&& self)
	{
		visitor.template Base<bases::X>("X", self);
		visitor.template Base<bases::A>("A", self);
		visitor.template Base<bases::B>("B", self);
		visitor.Field("own", self.own);
		visitor.Done();
	}
};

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
	// 古いデータにない名前は初期値のまま。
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

bases::AB OldAB()
{
	bases::AB old;
	old.a = 11;
	old.b = 22;
	old.own = 33;
	return old;
}

TEST(EvolvingTest, ReadsBasesAfterReordering)
{
	const auto bytes = auto_serial::Write(OldAB());
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<bases::BA>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->a, 11);
	EXPECT_EQ(loaded->b, 22);
	EXPECT_EQ(loaded->own, 33);
}

TEST(EvolvingTest, ReadsBasesAfterRemovingTheFirst)
{
	const auto bytes = auto_serial::Write(OldAB());
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<bases::OnlyB>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->b, 22);
	EXPECT_EQ(loaded->own, 33);
}

TEST(EvolvingTest, LeavesReplacedBaseAtItsDefault)
{
	const auto bytes = auto_serial::Write(OldAB());
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<bases::Swapped>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->x, 0);
	EXPECT_EQ(loaded->own, 33);
}

TEST(EvolvingTest, ReadsBasesAfterAddingOneInFront)
{
	const auto bytes = auto_serial::Write(OldAB());
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<bases::XAB>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->x, 0);
	EXPECT_EQ(loaded->a, 11);
	EXPECT_EQ(loaded->b, 22);
	EXPECT_EQ(loaded->own, 33);
}

TEST(EvolvingTest, ReportsTypeMismatchWithPath)
{
	// hp に文字列を書いた Save を作る。
	std::vector<std::byte> payload;
	auto_serial::internal::EvolvingNames names;
	{
		auto_serial::internal::EvolvingWriter inner(payload, names);
		// 型の印は int のまま、種類だけを bytes にする。
		inner.Key("hp", auto_serial::internal::EvolvingTypeOf<int>(),
		          auto_serial::internal::WireType::kBytes);
		inner.Value(std::string("not a number"));
	}
	// 名前の表と、外側の長さを付ける。
	std::vector<std::byte> bytes;
	auto_serial::internal::ByteOutput out(bytes);
	names.WriteTo(out);
	out.PutVarint(payload.size());
	bytes.insert(bytes.end(), payload.begin(), payload.end());

	const auto loaded = auto_serial::Read<game::v2::Save>(bytes);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kTypeMismatch);
	EXPECT_EQ(loaded.error().path, "hp");
}

std::vector<std::byte> Bytes(std::initializer_list<int> values)
{
	std::vector<std::byte> bytes;
	for (const int value : values)
	{
		bytes.push_back(static_cast<std::byte>(value));
	}
	return bytes;
}

// 名前の表は先頭に 1 つだけあり、入れ子の型でも同じ名前は 1 度しか入らない。
// 表の 1 行は、名前の長さ、名前、型の印。
TEST(EvolvingTest, WritesEachNameOnceInFrontOfTheValue)
{
	// vector<Node> の型の印は 128 以上なので、varint で 2 バイト以上になる。
	std::uint32_t list =
	    auto_serial::internal::EvolvingTypeOf<std::vector<game::Node>>();
	ASSERT_GE(list, 128u);
	ASSERT_LT(list, 1u << 21);

	// 表: "value" (符号つきの整数) と "children"。
	std::vector<std::byte> expected =
	    Bytes({2, 5, 'v', 'a', 'l', 'u', 'e', 2, 8, 'c', 'h', 'i', 'l', 'd',
	           'r', 'e', 'n'});
	for (; list >= 0x80; list >>= 7)
	{
		expected.push_back(static_cast<std::byte>((list & 0x7F) | 0x80));
	}
	expected.push_back(static_cast<std::byte>(list));
	const std::vector<std::byte> body =
	    Bytes({// 外の Node: 長さ、value = 1、children の長さ。
	           9, (0 << 2) | 0, 2, (1 << 2) | 3, 5,
	           // 中の Node: 長さ、value = 2、空の children。
	           4, (0 << 2) | 0, 4, (1 << 2) | 3, 0});
	expected.insert(expected.end(), body.begin(), body.end());

	const game::Node node(1, {game::Node(2, {})});
	EXPECT_EQ(auto_serial::Write(node).value(), expected);
	// 名前のない値にも、空の表が付く。
	EXPECT_EQ(auto_serial::Write(true).value(), Bytes({0, 1}));
}

// 名前を変えたメンバーは別のメンバーなので、前の名前の値は読まない。
TEST(EvolvingTest, DoesNotReadAMemberUnderAnotherName)
{
	// "hq" という名前で 7 を書いた Save。
	const auto bytes = Bytes({1, 2, 'h', 'q', 2, 2, (0 << 2) | 0, 14});
	const auto loaded = auto_serial::Read<game::v2::Save>(bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->hp, 0);

	// 名前を "hp" にすれば読める。
	const auto same = auto_serial::Read<game::v2::Save>(
	    Bytes({1, 2, 'h', 'p', 2, 2, (0 << 2) | 0, 14}));
	ASSERT_TRUE(same.has_value()) << auto_serial::ToString(same.error());
	EXPECT_EQ(same->hp, 7);
}

// 型を変えたメンバーも別のメンバーなので、前の値を読まず、初期値のまま。
TEST(EvolvingTest, DoesNotReadAMemberOfAnotherType)
{
	retyped::Old old;
	old.count = -1;
	old.wide = -70000;
	old.label = "abc";
	old.list = {1, 2, 3};
	old.kept = 8;
	const auto bytes = auto_serial::Write(old);
	ASSERT_TRUE(bytes.has_value());

	const auto loaded = auto_serial::Read<retyped::New>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << auto_serial::ToString(loaded.error());
	EXPECT_EQ(loaded->count, 5u);
	EXPECT_EQ(loaded->label, std::vector<int>{9});
	EXPECT_EQ(loaded->list, std::vector<std::string>{"default"});
	// 同じ符号のまま広げた整数は、前の値を読む。
	EXPECT_EQ(loaded->wide, -70000);
	EXPECT_EQ(loaded->kept, 8);

	// 逆向きも同じ。
	retyped::New fresh;
	fresh.count = 3;
	fresh.wide = 12;
	fresh.kept = 4;
	const auto back =
	    auto_serial::Read<retyped::Old>(auto_serial::Write(fresh).value());
	ASSERT_TRUE(back.has_value()) << auto_serial::ToString(back.error());
	EXPECT_EQ(back->count, 0);
	EXPECT_EQ(back->label, "");
	EXPECT_TRUE(back->list.empty());
	EXPECT_EQ(back->wide, 12);
	EXPECT_EQ(back->kept, 4);
}

template <typename A, typename B>
constexpr bool kSameMark = auto_serial::internal::EvolvingTypeOf<A>() ==
                           auto_serial::internal::EvolvingTypeOf<B>();

// 型の印は、同じ値として読める型で同じになる。
static_assert(kSameMark<int, std::int64_t>);
static_assert(kSameMark<game::Color, std::underlying_type_t<game::Color>>);
static_assert(kSameMark<std::vector<int>, std::array<std::int8_t, 3>>);
static_assert(kSameMark<std::map<std::string, int>,
                        std::vector<std::pair<std::string, int>>>);
static_assert(kSameMark<std::optional<int>, std::unique_ptr<int>>);
static_assert(
    kSameMark<std::variant<int, float>, std::variant<int, float, std::string>>);

static_assert(!kSameMark<int, unsigned>);
static_assert(!kSameMark<int, bool>);
static_assert(!kSameMark<int, std::optional<int>>);
static_assert(!kSameMark<std::string, std::vector<int>>);
static_assert(!kSameMark<std::vector<int>, std::vector<unsigned>>);
static_assert(!kSameMark<std::pair<int, float>, std::pair<float, int>>);
static_assert(!kSameMark<std::string, game::Enemy>);

TEST(EvolvingTest, RejectsANameOutsideTheTable)
{
	const auto loaded =
	    auto_serial::Read<game::v2::Save>(Bytes({0, 2, (3 << 2) | 0, 1}));
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kBadValue);
}

TEST(EvolvingTest, RejectsABrokenNameTable)
{
	const auto code = [](const std::vector<std::byte>& bytes)
	{
		const auto loaded = auto_serial::Read<int>(bytes);
		EXPECT_FALSE(loaded.has_value());
		return loaded.has_value() ? ErrorCode::kSyntax : loaded.error().code;
	};
	// 空のデータ。
	EXPECT_EQ(code(Bytes({})), ErrorCode::kUnexpectedEnd);
	// 名前の数が、残りのバイト数より多い。
	EXPECT_EQ(code(Bytes({5, 1, 'a'})), ErrorCode::kBadLength);
	EXPECT_EQ(code(Bytes({0xFF, 0xFF, 0xFF, 0xFF, 0x0F})),
	          ErrorCode::kBadLength);
	// 名前の長さが、残りのバイト数より多い。
	EXPECT_EQ(code(Bytes({1, 9, 'a'})), ErrorCode::kBadLength);
	// 名前の長さの途中で終わっている。
	EXPECT_EQ(code(Bytes({1, 0x80})), ErrorCode::kUnexpectedEnd);
	// 型の印がない。
	EXPECT_EQ(code(Bytes({1, 1, 'a'})), ErrorCode::kUnexpectedEnd);
	// 型の印が 32 ビットに収まらない。
	EXPECT_EQ(code(Bytes({1, 1, 'a', 0xFF, 0xFF, 0xFF, 0xFF, 0x1F, 0})),
	          ErrorCode::kBadValue);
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
