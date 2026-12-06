#ifndef AUTO_SERIAL_SAMPLE_BOSS_H_
#define AUTO_SERIAL_SAMPLE_BOSS_H_

#include <string>
#include <utility>
#include <vector>

#include "auto_serial/marker.h"

namespace sample
{

class Boss
{
	AUTO_SERIAL_CLASS(Boss)
public:
	Boss() = default;
	Boss(int hp, std::string name) : hp_(hp), name_(std::move(name)) {}

	bool operator==(const Boss&) const = default;

private:
	int hp_ = 0;
	std::string name_;
};

struct Stage
{
	AUTO_SERIAL_CLASS(Stage)
	Stage(std::vector<Boss> bosses, float time)
	    : bosses(std::move(bosses)), time(time)
	{
	}

	std::vector<Boss> bosses;
	float time = 0.0f;

	bool operator==(const Stage&) const = default;
};

}  // namespace sample

#endif  // AUTO_SERIAL_SAMPLE_BOSS_H_
