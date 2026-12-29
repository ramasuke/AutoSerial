#include "auto_serial_gen/run.h"

#include <algorithm>
#include <set>
#include <system_error>
#include <utility>

#include "auto_serial_gen/files.h"
#include "auto_serial_gen/generator.h"
#include "auto_serial_gen/hierarchy.h"
#include "auto_serial_gen/lexer.h"
#include "auto_serial_gen/lock.h"
#include "auto_serial_gen/preprocessor.h"

namespace auto_serial_gen
{

namespace fs = std::filesystem;

std::vector<RecordType> ParseSource(std::string_view source,
                                    const std::string& file,
                                    const std::set<std::string>& ignored_macros,
                                    Diagnostics& diagnostics)
{
	std::set<std::string> ignored = DefaultIgnoredMacros();
	ignored.insert(ignored_macros.begin(), ignored_macros.end());
	const std::vector<Token> tokens = Lex(source, file, diagnostics);
	const std::vector<Token> expanded = Preprocess(tokens, file, diagnostics);
	return Parse(expanded, file, ignored, diagnostics);
}

std::vector<ParsedHeader> ParseHeaders(
    const std::vector<fs::path>& files,
    const std::set<std::string>& ignored_macros,
    Diagnostics& diagnostics)
{
	std::vector<ParsedHeader> headers;
	for (const fs::path& file : files)
	{
		const auto source = ReadFile(file);
		if (!source)
		{
			diagnostics.Error(file.string(), 0, 0, "AS0400",
			                  "cannot read the file");
			continue;
		}
		// 印の無いヘッダーは字句解析まで行かずに済ませる。
		std::vector<RecordType> types;
		if (source->find("AUTO_SERIAL_CLASS") != std::string::npos)
		{
			types = ParseSource(*source, file.string(), ignored_macros,
			                    diagnostics);
		}
		headers.push_back({.path = file, .types = std::move(types)});
	}
	return headers;
}

namespace
{

// 前に生成したファイルを消す。手で書いたファイルなら残す。
void RemoveGenerated(const fs::path& path)
{
	if (const auto old = ReadFile(path); old && IsGeneratedContent(*old))
	{
		std::error_code error;
		fs::remove(path, error);
	}
}

// 派生クラスの一覧のヘッダーが読む生成物。元のヘッダーのものを先頭に、
// 派生クラスのあるヘッダーのものを並べる。
std::vector<std::string> PolyIncludes(const ParsedHeader& header,
                                      const Hierarchy& hierarchy,
                                      const Options& options,
                                      const fs::path& directory)
{
	std::vector<std::string> includes{GeneratedFileName(header.path)};
	std::set<std::string> others;
	for (const RecordType& type : header.types)
	{
		for (const auto& [name, path] :
		     hierarchy.DerivedOf(type.QualifiedName()))
		{
			std::error_code error;
			others.insert(IncludePath(options.OutputDirectoryFor(path, error) /
			                              GeneratedFileName(path),
			                          directory));
		}
	}
	others.erase(includes.front());
	includes.insert(includes.end(), others.begin(), others.end());
	return includes;
}

}  // namespace

int Run(const Options& options, std::ostream& out, std::ostream& err)
{
	Diagnostics diagnostics;
	const auto report = [&]
	{
		for (const Diagnostic& diagnostic : diagnostics.list())
		{
			err << Format(diagnostic) << '\n';
		}
		return 1;
	};

	// 1. 読む。
	const std::vector<fs::path> header_paths =
	    CollectHeaders(options.inputs(), diagnostics);
	const std::vector<ParsedHeader> parsed_headers =
	    ParseHeaders(header_paths, options.ignored_macros(), diagnostics);
	if (diagnostics.HasErrors())
	{
		return report();
	}

	// 2. lock を今の型に合わせる。印の付いた型が無ければ lock
	// ファイルに触らない。
	const bool has_types =
	    std::ranges::any_of(parsed_headers, [](const ParsedHeader& header)
	                        { return !header.types.empty(); });
	const Hierarchy hierarchy(parsed_headers);
	Lock lock;
	if (has_types)
	{
		const fs::path& lock_path = options.lock_path();
		if (!lock.Load(ReadFile(lock_path).value_or(""), lock_path.string(),
		               diagnostics))
		{
			return report();
		}
		for (const auto& [path, types] : parsed_headers)
		{
			for (const RecordType& type : types)
			{
				lock.Update(type);
			}
		}
		lock.NumberTypes(hierarchy.numbered());
		if (diagnostics.HasErrors())
		{
			return report();
		}
	}

	// 3. 書く。印をすべて外したヘッダーは、古い生成物を消す。
	int written = 0;
	int unchanged = 0;
	const auto write = [&](const fs::path& path, const std::string& content)
	{
		const WriteResult result = WriteIfChanged(path, content, diagnostics);
		written += result == WriteResult::kWritten;
		unchanged += result == WriteResult::kUnchanged;
	};
	for (const auto& [path, types] : parsed_headers)
	{
		std::error_code error;
		const fs::path directory = options.OutputDirectoryFor(path, error);
		const fs::path output = directory / GeneratedFileName(path);
		if (types.empty())
		{
			RemoveGenerated(output);
			continue;
		}
		fs::create_directories(directory, error);
		write(output, GenerateHeader(path.filename().string(),
		                             IncludePath(path, directory), types,
		                             hierarchy, lock));
	}
	// 派生クラスの一覧は、ほかのヘッダーの生成物を読むので、あとで書く。
	for (const ParsedHeader& header : parsed_headers)
	{
		std::error_code error;
		const fs::path directory =
		    options.OutputDirectoryFor(header.path, error);
		const fs::path output = directory / PolyFileName(header.path);
		const std::string content = GeneratePolyHeader(
		    header.path.filename().string(),
		    PolyIncludes(header, hierarchy, options, directory), header.types,
		    hierarchy, lock);
		if (content.empty())
		{
			RemoveGenerated(output);
			continue;
		}
		write(output, content);
	}
	if (has_types)
	{
		WriteIfChanged(options.lock_path(), lock.Serialize(), diagnostics);
	}
	if (diagnostics.HasErrors())
	{
		return report();
	}

	out << "auto_serial_gen: " << header_paths.size() << " files scanned, "
	    << written << " written, " << unchanged << " unchanged\n";
	return 0;
}

}  // namespace auto_serial_gen
