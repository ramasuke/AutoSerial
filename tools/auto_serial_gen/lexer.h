#ifndef AUTO_SERIAL_GEN_LEXER_H_
#define AUTO_SERIAL_GEN_LEXER_H_

#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/token.h"

namespace auto_serial_gen
{

// コメントを捨てて字句に分ける。read_directives が true なら、行の頭の #
// から行の終わりまでを 1 つの kDirective にする。
std::vector<Token> Lex(std::string_view source,
                       const std::string& file,
                       Diagnostics& diagnostics,
                       bool read_directives = true);

// 字句の並びを、読める形の 1 行に戻す ("typename T, int N" など)。
std::string Join(const std::vector<Token>& tokens);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_LEXER_H_
