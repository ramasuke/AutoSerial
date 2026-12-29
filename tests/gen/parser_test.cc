#include "auto_serial_gen/parser.h"

#include <gtest/gtest.h>

#include "test_util.h"

namespace auto_serial_gen
{
namespace
{

using testing::ErrorCodes;
using testing::FieldNames;
using testing::ParseText;
using Names = std::vector<std::string>;
using Codes = std::vector<std::string>;

TEST(ParserTest, ReadsMembersOfEveryAcceptedForm)
{
	const auto parsed = ParseText(R"(
namespace game {
struct Boss { AUTO_SERIAL_CLASS(Boss)
  int32_t hp;
  float x = 1.0f;
  Vector3 p{};
  int a[4];
  int b, c;
  MY_API int d;
  ATTR(x) int e;
  [[maybe_unused]] int f;
  alignas(16) float g[4];
  std::map<std::string, std::vector<int>> h;
  std::function<void(int)> i;
  decltype(sizeof(int)) j;
  const char* k;
  struct Shot* l;
  enum Color m;
  mutable int n;
  std::array<int, 3> o = {1, 2, 3};
  std::string q = "a, b; c";
};
}
)");
	ASSERT_FALSE(parsed.diagnostics.HasErrors())
	    << Format(parsed.diagnostics.list()[0]);
	ASSERT_EQ(parsed.types.size(), 1u);
	const RecordType& boss = parsed.types[0];
	EXPECT_EQ(boss.QualifiedName(), "game::Boss");
	EXPECT_EQ(FieldNames(boss),
	          (Names{"hp", "x", "p", "a", "b", "c", "d", "e", "f", "g", "h",
	                 "i", "j", "k", "l", "m", "n", "o", "q"}));
}

TEST(ParserTest, SkipsEverythingThatIsNotAMember)
{
	const auto parsed = ParseText(R"(
struct S { AUTO_SERIAL_CLASS(S)
  S() = default;
  explicit S(int v) : v_(v), w_{v} {}
  ~S() {}
  int v() const { return v_; }
  auto w() -> int { return w_; }
  virtual void f() = 0;
  bool operator==(const S&) const = default;
  operator bool() const;
  S& operator=(const S& other) { v_ = other.v_; return *this; }
  FIELD(Texture) texture;
  void Take(Asset::Data data);
  static int count;
  static constexpr int kMax = 3;
  inline static int other = 0;
  using Alias = int;
  typedef int Old;
  friend struct Other;
  static_assert(sizeof(int) == 4);
  enum class Kind { kA, kB };
  struct Inner { int z; };
  template <typename T> void g(T) {}
  Q_OBJECT
  DISALLOW_COPY_AND_ASSIGN(S);
 private:
  int v_ = 0;
  int w_ = 0;
  AUTO_SERIAL_SKIP void* cache_ = nullptr;
  int : 3;
};
)");
	ASSERT_FALSE(parsed.diagnostics.HasErrors())
	    << Format(parsed.diagnostics.list()[0]);
	ASSERT_EQ(parsed.types.size(), 1u);
	const RecordType& s = parsed.types[0];
	EXPECT_EQ(FieldNames(s), (Names{"texture", "v_", "w_"}));
}

// 値を 1 つ包む型を作る 1 行のマクロは、型の外にあれば読み飛ばす。
TEST(ParserTest, SkipsUnknownMacrosOutsideTheType)
{
	const auto parsed = ParseText(R"(
namespace game {
AUTO_UNIT(UserId, int);
AUTO_UNIT(Hp, int)
struct Player { AUTO_SERIAL_CLASS(Player)
  UserId id;
  Hp hp;
};
AUTO_UNIT(Mp, int);
}
)");
	ASSERT_FALSE(parsed.diagnostics.HasErrors())
	    << Format(parsed.diagnostics.list()[0]);
	ASSERT_EQ(parsed.types.size(), 1u);
	EXPECT_EQ(parsed.types[0].QualifiedName(), "game::Player");
	EXPECT_EQ(FieldNames(parsed.types[0]), (Names{"id", "hp"}));
}

TEST(ParserTest, ReadsTheHeadOfTheType)
{
	const auto parsed = ParseText(R"(
namespace a::b { inline namespace v1 {
class DLL_EXPORT Boss final : public Enemy, private Base<int, 2> { AUTO_SERIAL_CLASS(Boss)
  int hp;
};
} }
)");
	ASSERT_EQ(parsed.types.size(), 1u);
	const RecordType& boss = parsed.types[0];
	EXPECT_EQ(boss.QualifiedName(), "a::b::v1::Boss");
	EXPECT_EQ(boss.bases, (Names{"Enemy", "Base<int, 2>"}));
	EXPECT_EQ(FieldNames(boss), Names{"hp"});
}

TEST(ParserTest, FindsNestedTypesAndTemplates)
{
	const auto parsed = ParseText(R"(
namespace game {
struct Outer {
  void f() { struct Local {}; }
  struct Inner { AUTO_SERIAL_CLASS(Inner) int a; };
};
template <typename T, int N = 3, typename... Rest>
struct Box { AUTO_SERIAL_CLASS(Box) T value[N]; };
struct NotMarked { int z; };
struct OnlyInnerMarked {
  struct Deep { AUTO_SERIAL_CLASS(Deep) int d; };
  void f() { AUTO_SERIAL_CLASS(Nothing) }
  int y;
};
}
)");
	ASSERT_FALSE(parsed.diagnostics.HasErrors())
	    << Format(parsed.diagnostics.list()[0]);
	ASSERT_EQ(parsed.types.size(), 3u);
	EXPECT_EQ(parsed.types[0].QualifiedName(), "game::Outer::Inner");
	EXPECT_EQ(parsed.types[1].QualifiedName(), "game::Box");
	EXPECT_EQ(parsed.types[2].QualifiedName(), "game::OnlyInnerMarked::Deep");
	EXPECT_EQ(FieldNames(parsed.types[2]), Names{"d"});
	EXPECT_EQ(parsed.types[1].template_parameters,
	          "typename T, int N, typename... Rest");
	EXPECT_EQ(parsed.types[1].template_arguments, "T, N, Rest...");
}

TEST(ParserTest, IgnoresTheOldMarkerOnTheHead)
{
	const auto parsed = ParseText("struct AUTO_SERIAL S { int a; };");
	EXPECT_FALSE(parsed.diagnostics.HasErrors());
	EXPECT_TRUE(parsed.types.empty());
}

TEST(ParserTest, ReadsPrivateMembersOfClassTemplates)
{
	const auto parsed = ParseText(
	    "template <typename T> class B { AUTO_SERIAL_CLASS(B) T a; };");
	ASSERT_FALSE(parsed.diagnostics.HasErrors());
	EXPECT_EQ(FieldNames(parsed.types[0]), Names{"a"});
}

TEST(ParserTest, ExpandsMacrosDefinedInTheSameFile)
{
	const auto parsed = ParseText(R"(
#define FIELDS(X) X(int, hp) X(float, speed)
#define DECLARE(type, name) type name;
struct S { AUTO_SERIAL_CLASS(S) FIELDS(DECLARE) };
)");
	ASSERT_EQ(parsed.types.size(), 1u);
	EXPECT_EQ(FieldNames(parsed.types[0]), (Names{"hp", "speed"}));
}

TEST(ParserTest, KeepsConditionalsInPlace)
{
	const auto parsed = ParseText(R"(
struct S { AUTO_SERIAL_CLASS(S)
  int a;
#if defined(EDITOR)
  int b;
#else
  int c;
#endif
};
)");
	ASSERT_FALSE(parsed.diagnostics.HasErrors());
	const RecordType& s = parsed.types[0];
	ASSERT_EQ(s.entries.size(), 6u);
	EXPECT_EQ(s.entries[1].directive, "#if defined(EDITOR)");
	EXPECT_EQ(s.entries[3].directive, "#else");
}

TEST(ParserTest, IgnoresMacrosGivenOnTheCommandLine)
{
	const auto parsed = ParseText(
	    "struct S { AUTO_SERIAL_CLASS(S) MY_BODY(S) int a; };", {"MY_BODY"});
	ASSERT_FALSE(parsed.diagnostics.HasErrors());
	EXPECT_EQ(FieldNames(parsed.types[0]), Names{"a"});
}

struct RejectCase
{
	const char* body;
	const char* code;
	int line;
	int column;
};

class ParserRejectTest : public ::testing::TestWithParam<RejectCase>
{
};

TEST_P(ParserRejectTest, ReportsCodeAndPosition)
{
	const RejectCase& c = GetParam();
	const auto parsed = ParseText(
	    std::string("struct S { AUTO_SERIAL_CLASS(S)\n") + c.body + "\n};");
	ASSERT_TRUE(parsed.diagnostics.HasErrors()) << c.body;
	const Diagnostic& first = parsed.diagnostics.list()[0];
	EXPECT_EQ(first.code, c.code) << c.body;
	EXPECT_EQ(first.line, c.line) << c.body;
	EXPECT_EQ(first.column, c.column) << c.body;
}

INSTANTIATE_TEST_SUITE_P(
    Unreadable,
    ParserRejectTest,
    ::testing::Values(
        RejectCase{"  SOMETHING(a, b);", "AS0201", 2, 3},
        RejectCase{"  MY_BODY\n public:\n  int a;", "AS0201", 2, 3},
        RejectCase{"  int& r;", "AS0205", 2, 8},
        RejectCase{"  const int c = 1;", "AS0206", 2, 13},
        RejectCase{"  int* const p;", "AS0206", 2, 14},
        RejectCase{"  union { int i; float f; };", "AS0207", 2, 3},
        RejectCase{"  struct In { int z; } in;", "AS0208", 2, 3},
        RejectCase{"  int a = b < c, d = e > f;", "AS0202", 2, 3},
        RejectCase{"  int (*callback)(int);", "AS0204", 2, 3},
        RejectCase{"  int (S::*method)(int);", "AS0204", 2, 3},
        RejectCase{"  int flags : 3;", "AS0209", 2, 7},
        RejectCase{"  int a\n#if X\n  , b\n#endif\n  ;", "AS0104", 3, 1},
        RejectCase{"#if X\n  int a;", "AS0106", 1, 1}));

TEST(ParserTest, RejectsConditionMacrosRedefinedAfterTheType)
{
	const auto parsed = ParseText(R"(
struct S { AUTO_SERIAL_CLASS(S)
#ifdef EDITOR
  int a;
#endif
};
#undef EDITOR
)");
	EXPECT_EQ(ErrorCodes(parsed.diagnostics), Codes{"AS0105"});
}

TEST(ParserTest, RejectsTypesThatCannotBeNamed)
{
	EXPECT_EQ(
	    ErrorCodes(
	        ParseText("namespace { struct S { AUTO_SERIAL_CLASS(S) int a; }; "
	                  "}")
	            .diagnostics),
	    Codes{"AS0010"});
	EXPECT_EQ(ErrorCodes(ParseText("template <typename T> struct O { struct "
	                               "S { AUTO_SERIAL_CLASS(S) int a; }; };")
	                         .diagnostics),
	          Codes{"AS0015"});
	EXPECT_EQ(
	    ErrorCodes(
	        ParseText(
	            "template <> struct B<int> { AUTO_SERIAL_CLASS(B) int a; };")
	            .diagnostics),
	    Codes{"AS0014"});
}

TEST(ParserTest, RejectsMembersNamedAfterABase)
{
	EXPECT_EQ(ErrorCodes(ParseText("struct D : Enemy, Base<int, 2> { "
	                               "AUTO_SERIAL_CLASS(D) int Enemy; int a; };")
	                         .diagnostics),
	          Codes{"AS0210"});
	EXPECT_FALSE(ParseText("struct D : Enemy { AUTO_SERIAL_CLASS(D) "
	                       "AUTO_SERIAL_SKIP int Enemy; int a; };")
	                 .diagnostics.HasErrors());
}

TEST(ParserTest, AcceptsSkippedMembersThatCannotBeRead)
{
	const auto parsed = ParseText(R"(
struct S { AUTO_SERIAL_CLASS(S)
  AUTO_SERIAL_SKIP int& r;
  AUTO_SERIAL_SKIP const int c = 1;
  AUTO_SERIAL_SKIP int (*callback)(int);
  int a;
};
)");
	ASSERT_FALSE(parsed.diagnostics.HasErrors())
	    << Format(parsed.diagnostics.list()[0]);
	EXPECT_EQ(FieldNames(parsed.types[0]), Names{"a"});
}

}  // namespace
}  // namespace auto_serial_gen
