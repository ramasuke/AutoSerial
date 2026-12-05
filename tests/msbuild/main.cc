#include "auto_serial/auto_serial.h"
#include "boss.auto_serial.h"

int main()
{
	const sample::Stage stage{{{100, "first"}, {5, "second"}}, 1.5f};

	const auto evolving = auto_serial::Write(stage);
	if (!evolving)
	{
		return 1;
	}
	const auto read = auto_serial::Read<sample::Stage>(*evolving);
	if (!read || !(*read == stage))
	{
		return 2;
	}

	const auto fixed = auto_serial::Write<auto_serial::Fixed>(stage);
	if (!fixed)
	{
		return 3;
	}
	const auto read_fixed =
	    auto_serial::Read<sample::Stage, auto_serial::Fixed>(*fixed);
	if (!read_fixed || !(*read_fixed == stage))
	{
		return 4;
	}
	return 0;
}
