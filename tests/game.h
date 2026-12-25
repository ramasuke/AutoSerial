#ifndef AUTO_SERIAL_TESTS_GAME_H_
#define AUTO_SERIAL_TESTS_GAME_H_

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "auto_serial/marker.h"

namespace game
{

enum class Color : std::uint8_t
{
	kRed,
	kGreen,
	kBlue,
};

struct Shot
{
	AUTO_SERIAL_CLASS(Shot)
	Shot() = default;
	Shot(float speed, Color color) : speed(speed), color(color) {}

	float speed = 0.0f;
	Color color = Color::kRed;

	bool operator==(const Shot&) const = default;
};

struct Enemy
{
	AUTO_SERIAL_CLASS(Enemy)
	Enemy() = default;

	std::string name;
	std::int32_t level = 0;

	bool operator==(const Enemy&) const = default;
};

// private のメンバーを持つ型
class Boss : public Enemy
{
	AUTO_SERIAL_CLASS(Boss)
public:
	Boss() = default;
	Boss(int hp, float angle) : hp_(hp), angle_(angle) {}

	int hp() const { return hp_; }
	float angle() const { return angle_; }
	std::vector<Shot>& shots() { return shots_; }
	const std::vector<Shot>& shots() const { return shots_; }

	bool operator==(const Boss&) const = default;

private:
	int hp_ = 100;
	float angle_ = 0.0f;
	std::vector<Shot> shots_;
	AUTO_SERIAL_SKIP void* texture_ = nullptr;
};

// 基底クラスと同じ名前のメンバーを持つ型。
struct NamedBoss : Enemy
{
	AUTO_SERIAL_CLASS(NamedBoss)
	NamedBoss() = default;

	std::string name;

	bool operator==(const NamedBoss&) const = default;
};

// 標準の型を一通り持つ型。
struct Everything
{
	AUTO_SERIAL_CLASS(Everything)
	Everything() = default;

	bool flag = false;
	char letter = 'a';
	std::int8_t tiny = 0;
	std::int64_t big = 0;
	std::uint64_t huge = 0;
	double precise = 0.0;
	std::string text;
	std::optional<int> maybe;
	std::optional<std::string> maybe_text;
	std::variant<int, std::string, Shot> choice;
	std::array<int, 3> fixed{};
	int c_array[2]{};
	std::pair<int, std::string> pair;
	std::tuple<bool, float, std::string> tuple;
	std::map<std::string, int> table;
	std::vector<std::vector<int>> nested;
	std::vector<bool> bits;
	std::optional<Boss> boss;

	bool operator==(const Everything& other) const
	{
		return flag == other.flag && letter == other.letter &&
		       tiny == other.tiny && big == other.big && huge == other.huge &&
		       precise == other.precise && text == other.text &&
		       maybe == other.maybe && maybe_text == other.maybe_text &&
		       choice == other.choice && fixed == other.fixed &&
		       c_array[0] == other.c_array[0] &&
		       c_array[1] == other.c_array[1] && pair == other.pair &&
		       tuple == other.tuple && table == other.table &&
		       nested == other.nested && bits == other.bits &&
		       boss == other.boss;
	}
};

// 自分を含む型。
struct Node
{
	AUTO_SERIAL_CLASS(Node)
	Node() = default;
	Node(int value, std::vector<Node> children)
	    : value(value), children(std::move(children))
	{
	}

	int value = 0;
	std::vector<Node> children;

	bool operator==(const Node&) const = default;
};

// メンバーを足し引きする型の、古い版と新しい版。
// 新しい版では angle を消し (番号 2 は引退)、phase (番号 4) を足した。
namespace v1
{
struct Save
{
	AUTO_SERIAL_CLASS(Save)
	Save() = default;

	int hp = 0;
	float angle = 0.0f;
	std::vector<Shot> shots;
};
}  // namespace v1

namespace v2
{
struct Save
{
	AUTO_SERIAL_CLASS(Save)
	Save() = default;

	int hp = 0;
	std::vector<Shot> shots;
	std::string phase = "start";
};
}  // namespace v2

}  // namespace game

#endif  // AUTO_SERIAL_TESTS_GAME_H_
