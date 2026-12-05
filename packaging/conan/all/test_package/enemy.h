#ifndef TEST_PACKAGE_ENEMY_H_
#define TEST_PACKAGE_ENEMY_H_

#include <string>

#include "auto_serial/marker.h"

struct AUTO_SERIAL Enemy
{
	int hp = 0;
	std::string name;

	bool operator==(const Enemy&) const = default;
};

#endif  // TEST_PACKAGE_ENEMY_H_
