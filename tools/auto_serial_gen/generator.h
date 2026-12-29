#ifndef AUTO_SERIAL_GEN_GENERATOR_H_
#define AUTO_SERIAL_GEN_GENERATOR_H_

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/hierarchy.h"
#include "auto_serial_gen/lock.h"
#include "auto_serial_gen/parser.h"

namespace auto_serial_gen
{

// source の生成物のファイル名。game.h → game.auto_serial.h
std::string GeneratedFileName(const std::filesystem::path& source);

// 派生クラスの一覧のファイル名。game.h → game.poly.auto_serial.h
std::string PolyFileName(const std::filesystem::path& source);

// 名前が生成物のものか。入力のヘッダーを集めるときに飛ばす。
bool IsGeneratedFileName(const std::filesystem::path& path);

// GenerateHeader が書いた中身か。手で書いたファイルを消さないための確認。
bool IsGeneratedContent(std::string_view content);

// 生成ヘッダーの中身。include_path は元のヘッダーを #include する文字列。
// 番号は lock から引く (Update と NumberTypes を済ませておく)。
std::string GenerateHeader(const std::string& source_name,
                           const std::string& include_path,
                           const std::vector<RecordType>& types,
                           const Hierarchy& hierarchy,
                           const Lock& lock);

// 派生クラスの一覧のヘッダーの中身。types の中に派生クラスのある型が
// なければ空。include_paths は、元のヘッダーと派生クラスのヘッダーの、
// 生成物を #include する文字列。
std::string GeneratePolyHeader(const std::string& source_name,
                               const std::vector<std::string>& include_paths,
                               const std::vector<RecordType>& types,
                               const Hierarchy& hierarchy,
                               const Lock& lock);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_GENERATOR_H_
