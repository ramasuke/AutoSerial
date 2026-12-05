#ifndef INSTALL_BOSS_H_
#define INSTALL_BOSS_H_

#include <string>
#include <utility>
#include <vector>

#include "auto_serial/marker.h"

class AUTO_SERIAL Boss
{
public:
	Boss() = default;
	Boss(int hp, std::string name) : hp_(hp), name_(std::move(name)) {}

	bool operator==(const Boss&) const = default;

private:
	int hp_ = 0;
	std::string name_;
};

struct AUTO_SERIAL Stage
{
	std::vector<Boss> bosses;
	float time = 0.0f;

	bool operator==(const Stage&) const = default;
};

#endif  // INSTALL_BOSS_H_
