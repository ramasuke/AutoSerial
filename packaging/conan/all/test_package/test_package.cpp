#include "auto_serial/auto_serial.h"
#include "enemy.auto_serial.h"

int main()
{
	const Enemy enemy{100, "first"};
	const auto bytes = auto_serial::Write(enemy);
	if (!bytes)
	{
		return 1;
	}
	const auto read = auto_serial::Read<Enemy>(*bytes);
	return read && *read == enemy ? 0 : 2;
}
