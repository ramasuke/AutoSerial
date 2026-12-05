#include "auto_serial_gen/lexer.h"

#include <array>
#include <cctype>

namespace auto_serial_gen
{
namespace
{

bool IsIdentifierStart(char c)
{
	const auto u = static_cast<unsigned char>(c);
	return std::isalpha(u) || c == '_' || u >= 0x80;
}

bool IsIdentifierChar(char c)
{
	return IsIdentifierStart(c) || std::isdigit(static_cast<unsigned char>(c));
}

bool IsStringPrefix(std::string_view s)
{
	return s == "L" || s == "u" || s == "U" || s == "u8";
}

bool IsRawStringPrefix(std::string_view s)
{
	return s == "R" || s == "LR" || s == "uR" || s == "UR" || s == "u8R";
}

// 長いものから並べる。>> は template の閉じが 2 つ並ぶので 1 つにしない。
constexpr std::array<std::string_view, 19> kPunctuators = {
    "...", "::", "##", "->", "&&", "||", "==", "!=", "<=", ">=",
    "+=",  "-=", "*=", "/=", "%=", "^=", "|=", "++", "--"};

class Lexer
{
public:
	Lexer(std::string_view source,
	      const std::string& file,
	      Diagnostics& diagnostics,
	      bool read_directives)
	    : source_(source),
	      file_(file),
	      diagnostics_(diagnostics),
	      read_directives_(read_directives)
	{
	}

	std::vector<Token> Run()
	{
		if (source_.starts_with("\xEF\xBB\xBF"))
		{
			position_ = 3;
		}
		bool line_start = true;
		while (position_ < source_.size())
		{
			const char c = source_[position_];
			if (c == '\n')
			{
				Advance();
				line_start = true;
				continue;
			}
			if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v')
			{
				Advance();
				continue;
			}
			if (c == '\\' && SkipLineContinuation())
			{
				continue;
			}
			if (c == '/' && Peek(1) == '/')
			{
				SkipLineComment();
				continue;
			}
			if (c == '/' && Peek(1) == '*')
			{
				SkipBlockComment();
				continue;
			}
			if (c == '#' && line_start && read_directives_)
			{
				tokens_.push_back(LexDirective());
				continue;
			}
			line_start = false;
			LexToken();
		}
		return std::move(tokens_);
	}

private:
	char Peek(std::size_t offset) const
	{
		return position_ + offset < source_.size() ? source_[position_ + offset]
		                                           : '\0';
	}

	void Advance()
	{
		if (source_[position_] == '\n')
		{
			++line_;
			column_ = 1;
		}
		else
		{
			++column_;
		}
		++position_;
	}

	bool SkipLineContinuation()
	{
		if (Peek(1) == '\n')
		{
			Advance();
			Advance();
			return true;
		}
		if (Peek(1) == '\r' && Peek(2) == '\n')
		{
			Advance();
			Advance();
			Advance();
			return true;
		}
		return false;
	}

	void SkipLineComment()
	{
		while (position_ < source_.size() && source_[position_] != '\n')
		{
			if (source_[position_] == '\\' && SkipLineContinuation())
			{
				continue;
			}
			Advance();
		}
	}

	void SkipBlockComment()
	{
		const int line = line_;
		const int column = column_;
		Advance();
		Advance();
		while (position_ < source_.size())
		{
			if (source_[position_] == '*' && Peek(1) == '/')
			{
				Advance();
				Advance();
				return;
			}
			Advance();
		}
		diagnostics_.Error(file_, line, column, "AS0002",
		                   "unterminated comment");
	}

	// 引用符で囲まれた中を、閉じの引用符まで写す。
	void CopyQuoted(std::string& text, char quote)
	{
		text += quote;
		Advance();
		while (position_ < source_.size() && source_[position_] != '\n')
		{
			const char c = source_[position_];
			text += c;
			Advance();
			if (c == '\\' && position_ < source_.size())
			{
				text += source_[position_];
				Advance();
				continue;
			}
			if (c == quote)
			{
				return;
			}
		}
	}

	Token LexDirective()
	{
		Token token;
		token.kind = TokenKind::kDirective;
		token.line = line_;
		token.column = column_;
		Advance();
		std::string text;
		while (position_ < source_.size() && source_[position_] != '\n')
		{
			const char c = source_[position_];
			if (c == '\\' && SkipLineContinuation())
			{
				text += ' ';
				continue;
			}
			if (c == '/' && Peek(1) == '/')
			{
				SkipLineComment();
				break;
			}
			if (c == '/' && Peek(1) == '*')
			{
				SkipBlockComment();
				text += ' ';
				continue;
			}
			if (c == '"' || c == '\'')
			{
				CopyQuoted(text, c);
				continue;
			}
			text += c == '\r' || c == '\t' ? ' ' : c;
			Advance();
		}
		const auto begin = text.find_first_not_of(' ');
		const auto end = text.find_last_not_of(' ');
		token.text = begin == std::string::npos
		                 ? ""
		                 : text.substr(begin, end - begin + 1);
		return token;
	}

	void Push(TokenKind kind, std::string text, int line, int column)
	{
		Token token;
		token.kind = kind;
		token.text = std::move(text);
		token.line = line;
		token.column = column;
		tokens_.push_back(std::move(token));
	}

	void LexQuoted(std::string prefix, char quote, int line, int column)
	{
		std::string text = std::move(prefix);
		const std::size_t before = text.size();
		CopyQuoted(text, quote);
		if (text.size() - before < 2 || text.back() != quote)
		{
			diagnostics_.Error(file_, line, column, "AS0001",
			                   "unterminated literal");
		}
		Push(quote == '"' ? TokenKind::kString : TokenKind::kCharacter,
		     std::move(text), line, column);
	}

	void LexRawString(std::string prefix, int line, int column)
	{
		std::string text = std::move(prefix);
		text += '"';
		Advance();
		std::string delimiter;
		while (position_ < source_.size() && source_[position_] != '(')
		{
			delimiter += source_[position_];
			text += source_[position_];
			Advance();
		}
		const std::string close = ")" + delimiter + "\"";
		while (position_ < source_.size())
		{
			if (source_.substr(position_).starts_with(close))
			{
				text += close;
				for (std::size_t k = 0; k < close.size(); ++k)
				{
					Advance();
				}
				Push(TokenKind::kString, std::move(text), line, column);
				return;
			}
			text += source_[position_];
			Advance();
		}
		diagnostics_.Error(file_, line, column, "AS0001",
		                   "unterminated raw string literal");
	}

	void LexToken()
	{
		const int line = line_;
		const int column = column_;
		const char c = source_[position_];
		if (IsIdentifierStart(c))
		{
			std::string text;
			while (position_ < source_.size() &&
			       IsIdentifierChar(source_[position_]))
			{
				text += source_[position_];
				Advance();
			}
			const char next =
			    position_ < source_.size() ? source_[position_] : '\0';
			if (next == '"' && IsRawStringPrefix(text))
			{
				LexRawString(std::move(text), line, column);
				return;
			}
			if ((next == '"' || next == '\'') && IsStringPrefix(text))
			{
				LexQuoted(std::move(text), next, line, column);
				return;
			}
			Push(TokenKind::kIdentifier, std::move(text), line, column);
			return;
		}
		if (std::isdigit(static_cast<unsigned char>(c)) ||
		    (c == '.' && std::isdigit(static_cast<unsigned char>(Peek(1)))))
		{
			std::string text;
			while (position_ < source_.size())
			{
				const char d = source_[position_];
				const bool sign = (d == '+' || d == '-') && !text.empty() &&
				                  (text.back() == 'e' || text.back() == 'E' ||
				                   text.back() == 'p' || text.back() == 'P');
				if (!IsIdentifierChar(d) && d != '.' && d != '\'' && !sign)
				{
					break;
				}
				text += d;
				Advance();
			}
			Push(TokenKind::kNumber, std::move(text), line, column);
			return;
		}
		if (c == '"' || c == '\'')
		{
			LexQuoted("", c, line, column);
			return;
		}
		for (const std::string_view punctuator : kPunctuators)
		{
			if (source_.substr(position_).starts_with(punctuator))
			{
				for (std::size_t k = 0; k < punctuator.size(); ++k)
				{
					Advance();
				}
				Push(TokenKind::kPunctuator, std::string(punctuator), line,
				     column);
				return;
			}
		}
		Advance();
		Push(TokenKind::kPunctuator, std::string(1, c), line, column);
	}

	std::string_view source_;
	const std::string& file_;
	Diagnostics& diagnostics_;
	bool read_directives_;
	std::size_t position_ = 0;
	int line_ = 1;
	int column_ = 1;
	std::vector<Token> tokens_;
};

bool IsWord(const Token& token)
{
	return token.kind == TokenKind::kIdentifier ||
	       token.kind == TokenKind::kNumber ||
	       token.kind == TokenKind::kString ||
	       token.kind == TokenKind::kCharacter;
}

}  // namespace

std::vector<Token> Lex(std::string_view source,
                       const std::string& file,
                       Diagnostics& diagnostics,
                       bool read_directives)
{
	return Lexer(source, file, diagnostics, read_directives).Run();
}

std::string Join(const std::vector<Token>& tokens)
{
	std::string text;
	for (std::size_t k = 0; k < tokens.size(); ++k)
	{
		const Token& token = tokens[k];
		if (k > 0)
		{
			const Token& previous = tokens[k - 1];
			const bool space = (IsWord(previous) && IsWord(token)) ||
			                   previous.Is(",") || previous.Is(";") ||
			                   previous.Is("...") || token.Is("=") ||
			                   previous.Is("=");
			if (space)
			{
				text += ' ';
			}
		}
		text += token.text;
	}
	return text;
}

}  // namespace auto_serial_gen
