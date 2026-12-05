#include "auto_serial_gen/lexer.h"

#include <gtest/gtest.h>

namespace auto_serial_gen
{
namespace
{

std::vector<std::string> Texts(const std::vector<Token>& tokens)
{
	std::vector<std::string> texts;
	for (const Token& token : tokens)
	{
		texts.push_back(token.text);
	}
	return texts;
}

TEST(LexerTest, DropsCommentsAndKeepsPositions)
{
	Diagnostics diagnostics;
	const auto tokens =
	    Lex("int /* a */ hp; // b\n  float x;", "t.h", diagnostics);
	EXPECT_EQ(Texts(tokens),
	          (std::vector<std::string>{"int", "hp", ";", "float", "x", ";"}));
	EXPECT_EQ(tokens[3].line, 2);
	EXPECT_EQ(tokens[3].column, 3);
	EXPECT_FALSE(diagnostics.HasErrors());
}

TEST(LexerTest, ReadsLiteralsAsOneToken)
{
	Diagnostics diagnostics;
	const auto tokens =
	    Lex("a = \"x;}\" 'y' u8\"z\" R\"d(})\")d\" 1'000.5e+3f;", "t.h",
	        diagnostics);
	EXPECT_EQ(Texts(tokens),
	          (std::vector<std::string>{"a", "=", "\"x;}\"", "'y'", "u8\"z\"",
	                                    "R\"d(})\")d\"", "1'000.5e+3f", ";"}));
}

TEST(LexerTest, ReadsDirectivesAsOneLine)
{
	Diagnostics diagnostics;
	const auto tokens =
	    Lex("#define A(x) \\\n  x + 1 // c\n  #if defined(B) /* c */\nint a;",
	        "t.h", diagnostics);
	ASSERT_EQ(tokens.size(), 5u);
	EXPECT_EQ(tokens[0].kind, TokenKind::kDirective);
	EXPECT_EQ(tokens[0].text, "define A(x)    x + 1");
	EXPECT_EQ(tokens[1].text, "if defined(B)");
	EXPECT_EQ(tokens[2].line, 4);
}

TEST(LexerTest, KeepsTemplateClosersSeparate)
{
	Diagnostics diagnostics;
	EXPECT_EQ(
	    Texts(Lex("std::vector<std::vector<int>> v;", "t.h", diagnostics)),
	    (std::vector<std::string>{"std", "::", "vector", "<", "std", "::",
	                              "vector", "<", "int", ">", ">", "v", ";"}));
}

TEST(LexerTest, ReportsUnterminatedLiteral)
{
	Diagnostics diagnostics;
	Lex("a = \"abc\nb;", "t.h", diagnostics);
	ASSERT_TRUE(diagnostics.HasErrors());
	EXPECT_EQ(diagnostics.list()[0].code, "AS0001");
}

}  // namespace
}  // namespace auto_serial_gen
