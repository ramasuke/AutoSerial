#include <iostream>
#include <string_view>

#include "auto_serial_gen/options.h"
#include "auto_serial_gen/run.h"

int main(int argc, char** argv)
{
	for (int index = 1; index < argc; ++index)
	{
		if (std::string_view(argv[index]) == "--version")
		{
			std::cout << "auto_serial_gen " AUTO_SERIAL_GEN_VERSION "\n";
			return 0;
		}
	}
	const auto options = auto_serial_gen::ParseArguments(argc, argv, std::cerr);
	if (!options)
	{
		return 2;
	}
	return auto_serial_gen::Run(*options, std::cout, std::cerr);
}
