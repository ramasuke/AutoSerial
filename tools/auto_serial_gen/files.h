#ifndef AUTO_SERIAL_GEN_FILES_H_
#define AUTO_SERIAL_GEN_FILES_H_

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "auto_serial_gen/diagnostic.h"

namespace auto_serial_gen
{

// 読めなければ nullopt。
std::optional<std::string> ReadFile(const std::filesystem::path& path);

enum class WriteResult
{
	kWritten,
	kUnchanged,
	kFailed,
};

// 中身が同じなら書かない (ビルドが無駄に走らないように)。
// 書けなければ AS0401 を足して kFailed。
WriteResult WriteIfChanged(const std::filesystem::path& path,
                           const std::string& content,
                           Diagnostics& diagnostics);

// ファイルはそのまま、フォルダは中のヘッダーを全部。どちらも生成物は除く。
// フォルダの中の、名前が . で始まるフォルダと CMake のビルドのフォルダ
// (CMakeCache.txt がある) には入らない。無いものは AS0400。
std::vector<std::filesystem::path> CollectHeaders(
    const std::vector<std::filesystem::path>& inputs, Diagnostics& diagnostics);

// output_directory に置く生成物から source を #include する文字列。
std::string IncludePath(const std::filesystem::path& source,
                        const std::filesystem::path& output_directory);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_FILES_H_
