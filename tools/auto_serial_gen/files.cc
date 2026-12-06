#include "auto_serial_gen/files.h"

#include <fstream>
#include <iterator>
#include <system_error>

#include "auto_serial_gen/generator.h"

namespace auto_serial_gen
{
namespace
{

namespace fs = std::filesystem;

bool IsHeader(const fs::path& path)
{
	if (IsGeneratedFileName(path))
	{
		return false;
	}
	const std::string extension = path.extension().string();
	return extension == ".h" || extension == ".hpp" || extension == ".hh" ||
	       extension == ".hxx";
}

// 使う側のソースではないフォルダ。ソースのフォルダの中にビルドのフォルダを
// 置くと、そこに入れた他人のヘッダー (FetchContent・vcpkg など) まで読んで
// しまうので、中に入らない。
bool IsSkippedDirectory(const fs::path& directory)
{
	// .git・.vs・.idea など。
	if (directory.filename().string().starts_with('.'))
	{
		return true;
	}
	// CMake のビルドのフォルダ。
	std::error_code error;
	return fs::exists(directory / "CMakeCache.txt", error);
}

}  // namespace

std::optional<std::string> ReadFile(const fs::path& path)
{
	std::ifstream stream(path, std::ios::binary);
	if (!stream)
	{
		return std::nullopt;
	}
	return std::string(std::istreambuf_iterator<char>(stream), {});
}

WriteResult WriteIfChanged(const fs::path& path,
                           const std::string& content,
                           Diagnostics& diagnostics)
{
	if (const auto existing = ReadFile(path); existing && *existing == content)
	{
		return WriteResult::kUnchanged;
	}
	std::ofstream stream(path, std::ios::binary | std::ios::trunc);
	stream << content;
	if (!stream)
	{
		diagnostics.Error(path.string(), 0, 0, "AS0401",
		                  "cannot write the file");
		return WriteResult::kFailed;
	}
	return WriteResult::kWritten;
}

std::vector<fs::path> CollectHeaders(const std::vector<fs::path>& inputs,
                                     Diagnostics& diagnostics)
{
	std::vector<fs::path> files;
	for (const fs::path& input : inputs)
	{
		if (std::error_code error; fs::is_directory(input, error))
		{
			for (fs::recursive_directory_iterator it(input, error), end;
			     !error && it != end; it.increment(error))
			{
				if (it->is_directory(error))
				{
					if (IsSkippedDirectory(it->path()))
					{
						it.disable_recursion_pending();
					}
				}
				else if (it->is_regular_file(error) && IsHeader(it->path()))
				{
					files.push_back(it->path());
				}
			}
		}
		else if (fs::is_regular_file(input, error))
		{
			// MSBuild は生成物も ClInclude として渡してくることがある。
			if (!IsGeneratedFileName(input))
			{
				files.push_back(input);
			}
		}
		else
		{
			diagnostics.Error(input.string(), 0, 0, "AS0400",
			                  "no such file or directory");
		}
	}
	return files;
}

std::string IncludePath(const fs::path& source,
                        const fs::path& output_directory)
{
	std::error_code error;
	const fs::path source_directory = fs::absolute(source, error).parent_path();
	if (fs::equivalent(source_directory, output_directory, error))
	{
		return source.filename().generic_string();
	}
	const fs::path relative =
	    fs::relative(fs::absolute(source, error), output_directory, error);
	// 上のフォルダへ戻る相対パスは、ビルドのフォルダが動くと壊れるので使わない。
	if (error || relative.empty() || *relative.begin() == "..")
	{
		return fs::absolute(source, error).generic_string();
	}
	return relative.generic_string();
}

}  // namespace auto_serial_gen
