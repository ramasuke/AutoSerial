#ifndef AUTO_SERIAL_GEN_GENERATOR_H_
#define AUTO_SERIAL_GEN_GENERATOR_H_

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/lock.h"
#include "auto_serial_gen/parser.h"

namespace auto_serial_gen
{

// source の生成物のファイル名。game.h → game.auto_serial.h
std::string GeneratedFileName(const std::filesystem::path& source);

// 名前が生成物のものか。入力のヘッダーを集めるときに飛ばす。
bool IsGeneratedFileName(const std::filesystem::path& path);

// GenerateHeader が書いた中身か。手で書いたファイルを消さないための確認。
bool IsGeneratedContent(std::string_view content);

// 生成ヘッダーの中身。include_path は元のヘッダーを #include する文字列。
// 番号は lock から引く (Update を済ませておく)。
std::string GenerateHeader(const std::string& source_name,
                           const std::string& include_path,
                           const std::vector<RecordType>& types,
                           const Lock& lock);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_GENERATOR_H_
