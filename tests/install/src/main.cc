#include "auto_serial/auto_serial.h"
#include "boss.auto_serial.h"

int main()
{
	const Stage stage{{{100, "first"}, {5, "second"}}, 1.5f};

	const auto bytes = auto_serial::Write(stage);
	if (!bytes)
	{
		return 1;
	}
	const auto loaded = auto_serial::Read<Stage>(*bytes);
	if (!loaded || !(*loaded == stage))
	{
		return 2;
	}
	const auto json = auto_serial::ToJson(stage);
	if (!json)
	{
		return 3;
	}
	const auto from_json = auto_serial::FromJson<Stage>(*json);
	return from_json && *from_json == stage ? 0 : 4;
}
