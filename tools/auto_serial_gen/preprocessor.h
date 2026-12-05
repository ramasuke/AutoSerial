#ifndef AUTO_SERIAL_GEN_PREPROCESSOR_H_
#define AUTO_SERIAL_GEN_PREPROCESSOR_H_

#include <string>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/token.h"

namespace auto_serial_gen
{

// 同じファイルで #define したマクロを展開する。#include は追わない。
// 条件の行 (#if など) と #define・#undef は、評価せずに並びに残す。
// ほかの前処理の行 (#include・#pragma など) は捨てる。
std::vector<Token> Preprocess(const std::vector<Token>& tokens,
                              const std::string& file,
                              Diagnostics& diagnostics);

// "if defined(X)" なら "if"。
std::string DirectiveName(const Token& directive);

bool IsConditionalDirective(const std::string& name);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_PREPROCESSOR_H_
