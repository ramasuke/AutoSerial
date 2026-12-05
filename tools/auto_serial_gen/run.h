#ifndef AUTO_SERIAL_GEN_RUN_H_
#define AUTO_SERIAL_GEN_RUN_H_

#include <filesystem>
#include <ostream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/options.h"
#include "auto_serial_gen/parser.h"

namespace auto_serial_gen
{

// 1 つのヘッダーの中身から、印の付いた型を拾う。
std::vector<RecordType> ParseSource(std::string_view source,
                                    const std::string& file,
                                    const std::set<std::string>& ignored_macros,
                                    Diagnostics& diagnostics);

struct ParsedHeader
{
	std::filesystem::path path;
	// 空なら印の付いた型が無い (古い生成物があれば消す)。
	std::vector<RecordType> types;
};

// files を順に読んで解析する。読めないファイルは AS0400。
std::vector<ParsedHeader> ParseHeaders(
    const std::vector<std::filesystem::path>& files,
    const std::set<std::string>& ignored_macros,
    Diagnostics& diagnostics);

// 生成して、終わりのコード (0 なら成功) を返す。
int Run(const Options& options, std::ostream& out, std::ostream& err);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_RUN_H_
