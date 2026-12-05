#include "auto_serial_gen/preprocessor.h"

#include <gtest/gtest.h>

#include "auto_serial_gen/lexer.h"

namespace auto_serial_gen
{
namespace
{

std::string Expand(std::string_view source, Diagnostics& diagnostics)
{
	std::vector<Token> tokens;
	for (const Token& token :
	     Preprocess(Lex(source, "t.h", diagnostics), "t.h", diagnostics))
	{
		if (token.kind != TokenKind::kDirective)
		{
			tokens.push_back(token);
		}
	}
	return Join(tokens);
}

TEST(PreprocessorTest, ExpandsObjectAndFunctionMacros)
{
	Diagnostics diagnostics;
	EXPECT_EQ(
	    Expand("#define N 3\n#define F(a, b) a b[N];\nF(int, hp)", diagnostics),
	    "int hp[3];");
	EXPECT_FALSE(diagnostics.HasErrors());
}

TEST(PreprocessorTest, ExpandsXMacros)
{
	Diagnostics diagnostics;
	EXPECT_EQ(Expand("#define FIELDS(X) X(int, hp) X(float, speed)\n"
	                 "#define DECLARE(type, name) type name;\n"
	                 "FIELDS(DECLARE)",
	                 diagnostics),
	          "int hp; float speed;");
}

TEST(PreprocessorTest, PastesAndStringizes)
{
	Diagnostics diagnostics;
	EXPECT_EQ(Expand("#define M(name) int name##_ = sizeof(#name);\nM(hp)",
	                 diagnostics),
	          "int hp_ = sizeof(\"hp\");");
}

TEST(PreprocessorTest, HandlesVariadicMacros)
{
	Diagnostics diagnostics;
	EXPECT_EQ(Expand("#define V(type, ...) type __VA_ARGS__;\nV(int, a, b)",
	                 diagnostics),
	          "int a, b;");
}

TEST(PreprocessorTest, DoesNotRecurseForever)
{
	Diagnostics diagnostics;
	EXPECT_EQ(Expand("#define A B\n#define B A\nA", diagnostics), "A");
}

TEST(PreprocessorTest, StopsExpandingAfterUndef)
{
	Diagnostics diagnostics;
	EXPECT_EQ(Expand("#define A 1\nA\n#undef A\nA", diagnostics), "1 A");
}

TEST(PreprocessorTest, KeepsConditionalsAndDropsIncludes)
{
	Diagnostics diagnostics;
	const auto tokens = Preprocess(
	    Lex("#include <x>\n#if X\nint a;\n#endif", "t.h", diagnostics), "t.h",
	    diagnostics);
	ASSERT_EQ(tokens.size(), 5u);
	EXPECT_EQ(DirectiveName(tokens[0]), "if");
	EXPECT_EQ(DirectiveName(tokens[4]), "endif");
}

TEST(PreprocessorTest, ReportsWrongArgumentCount)
{
	Diagnostics diagnostics;
	Expand("#define F(a, b) a b;\nF(int)", diagnostics);
	ASSERT_TRUE(diagnostics.HasErrors());
	EXPECT_EQ(diagnostics.list()[0].code, "AS0103");
}

}  // namespace
}  // namespace auto_serial_gen
