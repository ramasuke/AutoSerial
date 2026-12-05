#ifndef AUTO_SERIAL_GEN_TOKEN_H_
#define AUTO_SERIAL_GEN_TOKEN_H_

#include <set>
#include <string>
#include <string_view>

namespace auto_serial_gen
{

enum class TokenKind
{
	kIdentifier,
	kNumber,
	kString,
	kCharacter,
	kPunctuator,
	// 前処理の行。text は # のあとの 1 行 (継続行をつなぎ、コメントを除く)。
	kDirective,
};

struct Token
{
	TokenKind kind = TokenKind::kPunctuator;
	std::string text;
	int line = 0;
	int column = 0;
	// マクロの展開で、もう展開しない名前。
	std::set<std::string> hidden;
	// マクロの本体の ## 。展開のあとで前後をつなぐ。
	bool paste = false;

	bool Is(std::string_view s) const
	{
		return (kind == TokenKind::kPunctuator ||
		        kind == TokenKind::kIdentifier) &&
		       text == s;
	}
	bool IsIdentifier() const { return kind == TokenKind::kIdentifier; }
	bool IsIdentifier(std::string_view s) const
	{
		return kind == TokenKind::kIdentifier && text == s;
	}
};

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_TOKEN_H_
