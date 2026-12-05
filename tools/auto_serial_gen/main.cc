#include <iostream>

#include "auto_serial_gen/options.h"
#include "auto_serial_gen/run.h"

int main(int argc, char** argv)
{
	const auto options = auto_serial_gen::ParseArguments(argc, argv, std::cerr);
	if (!options)
	{
		return 2;
	}
	return auto_serial_gen::Run(*options, std::cout, std::cerr);
}
