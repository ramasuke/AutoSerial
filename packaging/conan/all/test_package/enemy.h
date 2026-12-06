#ifndef TEST_PACKAGE_ENEMY_H_
#define TEST_PACKAGE_ENEMY_H_

#include <string>
#include <utility>

#include "auto_serial/marker.h"

struct Enemy
{
	AUTO_SERIAL_CLASS(Enemy)
	Enemy(int hp, std::string name) : hp(hp), name(std::move(name)) {}

	int hp = 0;
	std::string name;

	bool operator==(const Enemy&) const = default;
};

#endif  // TEST_PACKAGE_ENEMY_H_
