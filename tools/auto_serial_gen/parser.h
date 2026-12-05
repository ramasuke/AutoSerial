#ifndef AUTO_SERIAL_GEN_PARSER_H_
#define AUTO_SERIAL_GEN_PARSER_H_

#include <set>
#include <string>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/token.h"

namespace auto_serial_gen
{

struct Field
{
	std::string name;
	// protected も含む。
	bool is_private = false;
	// AUTO_SERIAL_SKIP。書かないが、集成体のメンバーの数には入る。
	bool skipped = false;
	int line = 0;
	int column = 0;
};

// 型の中の並び。メンバーと、そのまま写す条件の行 (#if など)。
struct Entry
{
	enum class Kind
	{
		kField,
		kDirective,
	};
	Kind kind = Kind::kField;
	Field field;
	// "#if defined(X)" の形。
	std::string directive;
};

struct RecordType
{
	std::string name;
	// "game" や "game::v1"。一番外なら空。
	std::string namespace_name;
	// 入れ子の型なら外側の型 ("Outer")。
	std::string class_path;
	// 書いてあるとおりの基底クラス (型は解決しない)。
	std::vector<std::string> bases;
	std::vector<Entry> entries;
	// template の型なら "typename T, int N" と "T, N"。
	std::string template_parameters;
	std::string template_arguments;
	bool has_friend = false;
	bool has_private = false;
	bool has_constructor = false;
	bool has_virtual = false;
	// 数えられないメンバー (SKIP した関数ポインターなど) がある。
	bool has_unknown = false;
	bool has_conditional = false;
	int line = 0;
	int column = 0;

	bool is_template() const { return !template_parameters.empty(); }
	// "game::Boss"。template なら引数を付けない。
	std::string QualifiedName() const;
	// 生成コードで static_assert を書ける (ツールから集成体と分かる)。
	bool IsKnownAggregate() const;
};

// 字句の並び (Preprocess のあと) から、印の付いた型を拾う。
std::vector<RecordType> Parse(const std::vector<Token>& tokens,
                              const std::string& file,
                              const std::set<std::string>& ignored_macros,
                              Diagnostics& diagnostics);

// メンバーを作らないと分かっている、よくあるマクロ。
const std::set<std::string>& DefaultIgnoredMacros();

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_PARSER_H_
