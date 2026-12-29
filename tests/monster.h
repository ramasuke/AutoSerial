#ifndef AUTO_SERIAL_TESTS_MONSTER_H_
#define AUTO_SERIAL_TESTS_MONSTER_H_

#include <memory>

#include "actor.h"
#include "auto_serial/marker.h"

namespace actors
{

class Monster : public Actor
{
	AUTO_SERIAL_CLASS(Monster)
public:
	Monster() = default;
	explicit Monster(int hp) : hp_(hp) {}
	int hp() const { return hp_; }

private:
	int hp_ = 10;
};

namespace boss
{

// 別の名前空間にある孫。
struct Dragon : Monster
{
	AUTO_SERIAL_CLASS(Dragon)
	Dragon() = default;

	std::unique_ptr<Actor> rider;
};

}  // namespace boss

// 仮想継承。static_cast では Actor から下りられない。
struct Ghost : virtual Actor
{
	AUTO_SERIAL_CLASS(Ghost)
	Ghost() = default;

	float alpha = 0.5f;
};

// 印を付けたクラステンプレートを通した継承。
template <typename T>
struct Holder : Actor
{
	AUTO_SERIAL_CLASS(Holder)
	Holder() = default;

	T held{};
};

struct Chest : Holder<int>
{
	AUTO_SERIAL_CLASS(Chest)
	Chest() = default;

	bool locked = true;
};

class Sword : public Weapon
{
	AUTO_SERIAL_CLASS(Sword)
public:
	Sword() = default;
	int Damage() const override { return level * 2; }

	int edge = 0;
};

}  // namespace actors

#endif  // AUTO_SERIAL_TESTS_MONSTER_H_
