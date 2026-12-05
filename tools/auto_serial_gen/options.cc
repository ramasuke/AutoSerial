#include "auto_serial_gen/options.h"

#include <sstream>
#include <string_view>
#include <utility>

#include "auto_serial_gen/files.h"

namespace auto_serial_gen
{
namespace
{

namespace fs = std::filesystem;

constexpr std::string_view kUsage =
    "usage: auto_serial_gen [options] <file or directory>...\n"
    "  @<file>                read more arguments from <file>, one per line\n"
    "                         (UTF-8)\n"
    "  --lock <file>          lock file holding member numbers\n"
    "                         (default: ./auto_serial.lock)\n"
    "  --output-dir <dir>     write generated headers here instead of next\n"
    "                         to each source header\n"
    "  --ignore-macro <name>  treat <name> as a macro that declares no "
    "members\n"
    "  --version              print the version and exit\n";

struct Argument
{
	std::string text;
	// @<file> から読んだものは UTF-8、コマンドラインのものは OS の文字コード。
	bool is_utf8 = false;

	fs::path ToPath() const
	{
		return is_utf8 ? fs::path(std::u8string(text.begin(), text.end()))
		               : fs::path(text);
	}
};

// @<file> を中身の行に置き換える。読めなければ nullopt。
std::optional<std::vector<Argument>> ExpandResponseFiles(
    int argument_count, const char* const* arguments, std::ostream& err)
{
	std::vector<Argument> expanded;
	for (int index = 1; index < argument_count; ++index)
	{
		const std::string_view argument = arguments[index];
		if (!argument.starts_with('@'))
		{
			expanded.push_back({.text = std::string(argument)});
			continue;
		}
		std::optional<std::string> content =
		    ReadFile(fs::path(argument.substr(1)));
		if (!content)
		{
			err << "auto_serial_gen: cannot read '" << argument.substr(1)
			    << "'\n";
			return std::nullopt;
		}
		if (content->starts_with("\xEF\xBB\xBF"))
		{
			content->erase(0, 3);
		}
		std::istringstream lines(*content);
		std::string line;
		while (std::getline(lines, line))
		{
			if (!line.empty() && line.back() == '\r')
			{
				line.pop_back();
			}
			if (!line.empty())
			{
				expanded.push_back({.text = std::move(line), .is_utf8 = true});
			}
		}
	}
	return expanded;
}

}  // namespace

Options::Options(std::vector<fs::path> inputs,
                 fs::path lock_path,
                 std::optional<fs::path> output_directory,
                 std::set<std::string> ignored_macros)
    : inputs_(std::move(inputs)),
      lock_path_(std::move(lock_path)),
      output_directory_(std::move(output_directory)),
      ignored_macros_(std::move(ignored_macros))
{
}

std::optional<Options> Options::Create(std::vector<fs::path> inputs,
                                       std::optional<fs::path> lock,
                                       std::optional<fs::path> output_directory,
                                       std::set<std::string> ignored_macros)
{
	if (inputs.empty())
	{
		return std::nullopt;
	}
	return Options(std::move(inputs),
	               std::move(lock).value_or("auto_serial.lock"),
	               std::move(output_directory), std::move(ignored_macros));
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
	const std::optional<std::vector<Argument>> expanded =
	    ExpandResponseFiles(argument_count, arguments, err);
	if (!expanded)
	{
		return std::nullopt;
	}
	for (std::size_t index = 0; index < expanded->size(); ++index)
	{
		const std::string_view argument = (*expanded)[index].text;
		const bool has_value = index + 1 < expanded->size();
		if (argument == "--help" || argument == "-h")
		{
			err << kUsage;
			return std::nullopt;
		}
		if (argument == "--lock" && has_value)
		{
			lock = (*expanded)[++index].ToPath();
		}
		else if (argument == "--output-dir" && has_value)
		{
			output_directory = (*expanded)[++index].ToPath();
		}
		else if (argument == "--ignore-macro" && has_value)
		{
			ignored_macros.insert((*expanded)[++index].text);
		}
		else if (argument.starts_with("--"))
		{
			err << "auto_serial_gen: unknown option '" << argument << "'\n"
			    << kUsage;
			return std::nullopt;
		}
		else
		{
			inputs.push_back((*expanded)[index].ToPath());
		}
	}
	std::optional<Options> options =
	    Options::Create(std::move(inputs), std::move(lock),
	                    std::move(output_directory), std::move(ignored_macros));
	if (!options)
	{
		err << kUsage;
	}
	return options;
}

}  // namespace auto_serial_gen
