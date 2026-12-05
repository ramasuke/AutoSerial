#include "auto_serial_gen/options.h"

#include <string_view>
#include <utility>

namespace auto_serial_gen
{
namespace
{

namespace fs = std::filesystem;

constexpr std::string_view kUsage =
    "usage: auto_serial_gen [options] <file or directory>...\n"
    "  --lock <file>          lock file holding member numbers\n"
    "                         (default: ./auto_serial.lock)\n"
    "  --output-dir <dir>     write generated headers here instead of next\n"
    "                         to each source header\n"
    "  --ignore-macro <name>  treat <name> as a macro that declares no "
    "members\n"
    "  --accept-removal       allow members to disappear while others "
    "appear\n";

}  // namespace

Options::Options(std::vector<fs::path> inputs,
                 fs::path lock_path,
                 std::optional<fs::path> output_directory,
                 std::set<std::string> ignored_macros,
                 bool accept_removal)
    : inputs_(std::move(inputs)),
      lock_path_(std::move(lock_path)),
      output_directory_(std::move(output_directory)),
      ignored_macros_(std::move(ignored_macros)),
      accept_removal_(accept_removal)
{
}

std::optional<Options> Options::Create(std::vector<fs::path> inputs,
                                       std::optional<fs::path> lock,
                                       std::optional<fs::path> output_directory,
                                       std::set<std::string> ignored_macros,
                                       bool accept_removal)
{
	if (inputs.empty())
	{
		return std::nullopt;
	}
	return Options(std::move(inputs),
	               std::move(lock).value_or("auto_serial.lock"),
	               std::move(output_directory), std::move(ignored_macros),
	               accept_removal);
}

fs::path Options::OutputDirectoryFor(const fs::path& header,
                                     std::error_code& error) const
{
	return output_directory_ ? fs::absolute(*output_directory_, error)
	                         : fs::absolute(header, error).parent_path();
}

std::optional<Options> ParseArguments(int argument_count,
                                      const char* const* arguments,
                                      std::ostream& err)
{
	std::vector<fs::path> inputs;
	std::optional<fs::path> lock;
	std::optional<fs::path> output_directory;
	std::set<std::string> ignored_macros;
	bool accept_removal = false;
	for (int index = 1; index < argument_count; ++index)
	{
		const std::string_view argument = arguments[index];
		const bool has_value = index + 1 < argument_count;
		if (argument == "--help" || argument == "-h")
		{
			err << kUsage;
			return std::nullopt;
		}
		if (argument == "--accept-removal")
		{
			accept_removal = true;
		}
		else if (argument == "--lock" && has_value)
		{
			lock = arguments[++index];
		}
		else if (argument == "--output-dir" && has_value)
		{
			output_directory = arguments[++index];
		}
		else if (argument == "--ignore-macro" && has_value)
		{
			ignored_macros.insert(arguments[++index]);
		}
		else if (argument.starts_with("--"))
		{
			err << "auto_serial_gen: unknown option '" << argument << "'\n"
			    << kUsage;
			return std::nullopt;
		}
		else
		{
			inputs.emplace_back(argument);
		}
	}
	std::optional<Options> options =
	    Options::Create(std::move(inputs), std::move(lock),
	                    std::move(output_directory), std::move(ignored_macros),
	                    accept_removal);
	if (!options)
	{
		err << kUsage;
	}
	return options;
}

}  // namespace auto_serial_gen
