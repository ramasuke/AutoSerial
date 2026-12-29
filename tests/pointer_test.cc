#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "actor.poly.auto_serial.h"
#include "monster.poly.auto_serial.h"

namespace actors
{
namespace
{

using auto_serial::ErrorCode;
using auto_serial::Evolving;
using auto_serial::Expected;
using auto_serial::Fixed;

// 生成ツールが見ない、一覧にない型。
struct Hidden : Actor
{
};

struct Binary
{
	template <typename Format, typename T>
	static Expected<T> RoundTrip(const T& value)
	{
		auto bytes = auto_serial::Write<Format>(value);
		if (!bytes.has_value())
		{
			return auto_serial::Unexpected(bytes.error());
		}
		return auto_serial::Read<T, Format>(*bytes);
	}
};

struct AsEvolving
{
	template <typename T>
	static Expected<T> RoundTrip(const T& value)
	{
		return Binary::RoundTrip<Evolving>(value);
	}
};

struct AsFixed
{
	template <typename T>
	static Expected<T> RoundTrip(const T& value)
	{
		return Binary::RoundTrip<Fixed>(value);
	}
};

struct AsJson
{
	template <typename T>
	static Expected<T> RoundTrip(const T& value)
	{
		auto text = auto_serial::ToJson(value);
		if (!text.has_value())
		{
			return auto_serial::Unexpected(text.error());
		}
		return auto_serial::FromJson<T>(*text);
	}
};

template <typename Format>
class PointerTest : public ::testing::Test
{
};

using Formats = ::testing::Types<AsEvolving, AsFixed, AsJson>;
TYPED_TEST_SUITE(PointerTest, Formats, );

World MakeWorld()
{
	World world;
	auto dragon = std::make_unique<boss::Dragon>();
	dragon->name = "dragon";
	dragon->rider = std::make_unique<Monster>(7);
	dragon->children.push_back(std::make_unique<Ghost>());
	world.actors.push_back(std::move(dragon));
	world.actors.push_back(nullptr);
	world.actors.push_back(std::make_unique<Actor>());
	auto chest = std::make_unique<Chest>();
	chest->held = 5;
	chest->locked = false;
	world.actors.push_back(std::move(chest));
	auto ghost = std::make_unique<Ghost>();
	ghost->name = "ghost";
	ghost->alpha = 0.25f;
	world.actors.push_back(std::move(ghost));
	auto sword = std::make_unique<Sword>();
	sword->level = 4;
	sword->edge = 9;
	world.weapons.emplace("main", std::move(sword));
	world.camera = std::make_unique<Camera>();
	world.camera->zoom = 2.0f;
	world.path = std::make_unique<Point>();
	world.path->next = std::make_unique<Point>();
	world.path->next->x = 3;
	world.number = std::make_unique<int>(42);
	return world;
}

TYPED_TEST(PointerTest, KeepsTheDerivedTypes)
{
	const auto loaded = TypeParam::RoundTrip(MakeWorld());
	ASSERT_TRUE(loaded.has_value()) << ToString(loaded.error());
	ASSERT_EQ(loaded->actors.size(), 5u);

	const auto* dragon =
	    dynamic_cast<const boss::Dragon*>(loaded->actors[0].get());
	ASSERT_NE(dragon, nullptr);
	EXPECT_EQ(dragon->name, "dragon");
	EXPECT_EQ(dragon->hp(), 10);
	const auto* rider = dynamic_cast<const Monster*>(dragon->rider.get());
	ASSERT_NE(rider, nullptr);
	EXPECT_EQ(rider->hp(), 7);
	ASSERT_EQ(dragon->children.size(), 1u);
	EXPECT_NE(dynamic_cast<const Ghost*>(dragon->children[0].get()), nullptr);

	EXPECT_EQ(loaded->actors[1], nullptr);

	ASSERT_NE(loaded->actors[2], nullptr);
	const Actor& plain = *loaded->actors[2];
	EXPECT_TRUE(typeid(plain) == typeid(Actor));

	const auto* chest = dynamic_cast<const Chest*>(loaded->actors[3].get());
	ASSERT_NE(chest, nullptr);
	EXPECT_EQ(chest->held, 5);
	EXPECT_FALSE(chest->locked);

	const auto* ghost = dynamic_cast<const Ghost*>(loaded->actors[4].get());
	ASSERT_NE(ghost, nullptr);
	EXPECT_EQ(ghost->name, "ghost");
	EXPECT_EQ(ghost->alpha, 0.25f);

	ASSERT_TRUE(loaded->weapons.contains("main"));
	EXPECT_EQ(loaded->weapons.at("main")->Damage(), 8);
	EXPECT_EQ(dynamic_cast<const Sword&>(*loaded->weapons.at("main")).edge, 9);

	ASSERT_NE(loaded->camera, nullptr);
	EXPECT_EQ(loaded->camera->zoom, 2.0f);
	ASSERT_NE(loaded->path, nullptr);
	ASSERT_NE(loaded->path->next, nullptr);
	EXPECT_EQ(loaded->path->next->x, 3);
	EXPECT_EQ(loaded->path->next->next, nullptr);
	ASSERT_NE(loaded->number, nullptr);
	EXPECT_EQ(*loaded->number, 42);
}

TYPED_TEST(PointerTest, KeepsNullPointers)
{
	const auto loaded = TypeParam::RoundTrip(World());
	ASSERT_TRUE(loaded.has_value()) << ToString(loaded.error());
	EXPECT_EQ(loaded->camera, nullptr);
	EXPECT_EQ(loaded->path, nullptr);
	EXPECT_EQ(loaded->number, nullptr);
}

TYPED_TEST(PointerTest, WorksAtTheTopLevel)
{
	const std::unique_ptr<Actor> actor = std::make_unique<Monster>(3);
	const auto loaded = TypeParam::RoundTrip(actor);
	ASSERT_TRUE(loaded.has_value()) << ToString(loaded.error());
	const auto* monster = dynamic_cast<const Monster*>(loaded->get());
	ASSERT_NE(monster, nullptr);
	EXPECT_EQ(monster->hp(), 3);
}

// 基底クラスの部分だけを黙って書かない。
TYPED_TEST(PointerTest, FailsToWriteATypeNotInTheList)
{
	World world;
	world.actors.push_back(std::make_unique<Actor>());
	world.actors.push_back(std::make_unique<Actor>());
	world.actors[1]->children.push_back(std::make_unique<Hidden>());
	const auto loaded = TypeParam::RoundTrip(world);
	ASSERT_FALSE(loaded.has_value());
	EXPECT_EQ(loaded.error().code, ErrorCode::kUnknownType);
	EXPECT_EQ(loaded.error().path, "actors[1].children[0]");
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

TEST(PointerFormatTest, EvolvingWritesTheTypeNumberThenTheValue)
{
	const std::unique_ptr<Camera> camera = std::make_unique<Camera>();
	const auto id = static_cast<int>(auto_serial::Fields<Camera>::kTypeId);
	// 全体の長さ、型の番号、中身の長さ、zoom の番号と種類、1.0f。
	EXPECT_EQ(auto_serial::Write(camera).value(),
	          Bytes({7, id, 5, (1 << 2) | 1, 0, 0, 0x80, 0x3F}));
	EXPECT_EQ(auto_serial::Write(std::unique_ptr<Camera>()).value(),
	          Bytes({0}));
}

TEST(PointerFormatTest, JsonWritesTheTypeName)
{
	const std::unique_ptr<Weapon> weapon = std::make_unique<Sword>();
	EXPECT_EQ(
	    auto_serial::ToJson(weapon).value(),
	    R"({"type":"actors::Sword","value":{"Weapon":{"level":1},"edge":0}})");
}

// 基底を変えても、型の番号は同じなので読める。
TEST(PointerFormatTest, ReadsAPointerToADerivedClassThroughTheBase)
{
	const std::unique_ptr<Monster> monster = std::make_unique<Monster>(8);
	const auto bytes = auto_serial::Write(monster);
	const auto loaded = auto_serial::Read<std::unique_ptr<Actor>>(*bytes);
	ASSERT_TRUE(loaded.has_value()) << ToString(loaded.error());
	EXPECT_EQ(dynamic_cast<const Monster&>(**loaded).hp(), 8);

	const auto wrong = auto_serial::Read<std::unique_ptr<Weapon>>(*bytes);
	ASSERT_FALSE(wrong.has_value());
	EXPECT_EQ(wrong.error().code, ErrorCode::kUnknownType);
}

TEST(PointerFormatTest, RejectsUnknownTypes)
{
	const auto binary =
	    auto_serial::Read<std::unique_ptr<Actor>>(Bytes({2, 99, 0}));
	ASSERT_FALSE(binary.has_value());
	EXPECT_EQ(binary.error().code, ErrorCode::kUnknownType);
	EXPECT_EQ(binary.error().detail, "99");

	// 抽象クラスは作れない。
	const auto id = static_cast<int>(auto_serial::Fields<Weapon>::kTypeId);
	const auto abstract =
	    auto_serial::Read<std::unique_ptr<Weapon>>(Bytes({2, id, 0}));
	ASSERT_FALSE(abstract.has_value());
	EXPECT_EQ(abstract.error().code, ErrorCode::kUnknownType);

	const auto json = auto_serial::FromJson<World>(
	    R"({"actors":[{"type":"actors::Nobody","value":{}}]})");
	ASSERT_FALSE(json.has_value());
	EXPECT_EQ(json.error().code, ErrorCode::kUnknownType);
	EXPECT_EQ(json.error().path, "actors[0]");
	EXPECT_EQ(json.error().detail, "actors::Nobody");
}

TEST(PointerFormatTest, RejectsBrokenData)
{
	const auto cut = auto_serial::Read<std::unique_ptr<Camera>>(Bytes({9, 1}));
	ASSERT_FALSE(cut.has_value());
	EXPECT_EQ(cut.error().code, ErrorCode::kBadLength);

	const auto json =
	    auto_serial::FromJson<std::unique_ptr<Camera>>(R"({"zoom":1})");
	ASSERT_FALSE(json.has_value());
	EXPECT_EQ(json.error().code, ErrorCode::kTypeMismatch);
}

}  // namespace
}  // namespace actors
