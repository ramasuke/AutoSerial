#include "auto_serial_gen/parser.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <utility>

#include "auto_serial_gen/lexer.h"
#include "auto_serial_gen/preprocessor.h"

namespace auto_serial_gen
{
namespace
{

constexpr std::size_t kNone = static_cast<std::size_t>(-1);

bool IsOpen(const Token& t) { return t.Is("(") || t.Is("[") || t.Is("{"); }
bool IsClose(const Token& t) { return t.Is(")") || t.Is("]") || t.Is("}"); }

bool IsUpperCaseName(const std::string& text)
{
	bool letter = false;
	for (const char c : text)
	{
		if (std::islower(static_cast<unsigned char>(c)))
		{
			return false;
		}
		letter = letter || std::isupper(static_cast<unsigned char>(c));
	}
	return letter;
}

// 丸かっこを型や飾りとして取る語。この直後の丸かっこは関数の引数ではない。
bool TakesParenthesizedOperand(const Token& t)
{
	static const std::set<std::string> kWords = {
	    "decltype", "alignas",    "__declspec", "__attribute__",
	    "noexcept", "sizeof",     "alignof",    "typeof",
	    "_Alignas", "__typeof__", "__typeof",   "requires"};
	return t.IsIdentifier() && kWords.contains(t.text);
}

bool IsTypeKeyword(const Token& t)
{
	static const std::set<std::string> kWords = {
	    "int",     "char",     "bool",     "float",   "double",   "long",
	    "short",   "unsigned", "signed",   "void",    "auto",     "wchar_t",
	    "char8_t", "char16_t", "char32_t", "const",   "volatile", "struct",
	    "class",   "union",    "enum",     "typename"};
	return t.IsIdentifier() && kWords.contains(t.text);
}

std::string JoinRange(const std::vector<const Token*>& tokens,
                      std::size_t begin,
                      std::size_t end)
{
	std::vector<Token> copy;
	for (std::size_t k = begin; k < end; ++k)
	{
		copy.push_back(*tokens[k]);
	}
	return Join(copy);
}

// tokens[open] の開きかっこに対応する閉じの位置。
std::size_t MatchGroup(const std::vector<const Token*>& tokens,
                       std::size_t open)
{
	int depth = 0;
	for (std::size_t k = open; k < tokens.size(); ++k)
	{
		if (IsOpen(*tokens[k]))
		{
			++depth;
		}
		else if (IsClose(*tokens[k]) && --depth == 0)
		{
			return k;
		}
	}
	return tokens.size();
}

// [[...]]・alignas(...)・__declspec(...)・__attribute__((...)) を除き、
// AUTO_SERIAL_SKIP を見つけたら skipped を立てて除く。
std::vector<const Token*> StripDecorations(
    const std::vector<const Token*>& tokens, bool* skipped)
{
	std::vector<const Token*> result;
	for (std::size_t k = 0; k < tokens.size(); ++k)
	{
		const Token& t = *tokens[k];
		if (t.Is("[") && k + 1 < tokens.size() && tokens[k + 1]->Is("["))
		{
			k = MatchGroup(tokens, k);
			continue;
		}
		if ((t.IsIdentifier("alignas") || t.IsIdentifier("__declspec") ||
		     t.IsIdentifier("__attribute__") || t.IsIdentifier("_Alignas")) &&
		    k + 1 < tokens.size() && tokens[k + 1]->Is("("))
		{
			k = MatchGroup(tokens, k + 1);
			continue;
		}
		if (t.IsIdentifier("AUTO_SERIAL_SKIP"))
		{
			if (skipped != nullptr)
			{
				*skipped = true;
			}
			continue;
		}
		result.push_back(&t);
	}
	return result;
}

// 先頭の「飾りのマクロ (引数付き)」を読み飛ばした位置。
//   ATTR(x) int hp;  → int の位置
//   Boss(int hp);    → 0 (コンストラクタ)
std::size_t DeclarationStart(const std::vector<const Token*>& tokens)
{
	static const std::set<std::string> kStops = {
	    ";",  "=", "{",  ":",        "const", "noexcept", "override", "final",
	    "->", "&", "&&", "volatile", "throw", "requires", "try"};
	std::size_t k = 0;
	while (k + 1 < tokens.size() && tokens[k]->IsIdentifier() &&
	       tokens[k + 1]->Is("(") && !TakesParenthesizedOperand(*tokens[k]) &&
	       !IsTypeKeyword(*tokens[k]))
	{
		const std::size_t close = MatchGroup(tokens, k + 1);
		const bool names_follow = close + 1 < tokens.size() &&
		                          tokens[close + 1]->IsIdentifier() &&
		                          !kStops.contains(tokens[close + 1]->text);
		if (close >= tokens.size() ||
		    (!names_follow && tokens.size() - close < 3) ||
		    kStops.contains(tokens[close + 1]->text))
		{
			break;
		}
		k = close + 1;
	}
	return k;
}

// 関数の引数の丸かっこの位置。なければ kNone。
std::size_t FindParameterList(const std::vector<const Token*>& tokens,
                              std::size_t start)
{
	int angle = 0;
	for (std::size_t k = start; k < tokens.size(); ++k)
	{
		const Token& t = *tokens[k];
		if (angle == 0 && (t.Is("=") || t.Is("{") || t.Is(":")))
		{
			return kNone;
		}
		if (t.Is("<") && k > start && tokens[k - 1]->IsIdentifier())
		{
			++angle;
			continue;
		}
		if (t.Is(">") && angle > 0)
		{
			--angle;
			continue;
		}
		if (t.Is("("))
		{
			if (angle > 0 ||
			    (k > start && TakesParenthesizedOperand(*tokens[k - 1])))
			{
				k = MatchGroup(tokens, k);
				continue;
			}
			return k;
		}
		if (t.Is("["))
		{
			k = MatchGroup(tokens, k);
		}
	}
	return kNone;
}

struct Scope
{
	std::string namespace_name;
	std::string class_path;
	bool anonymous = false;
	bool in_template = false;
};

std::string Qualify(const std::string& outer, const std::string& name)
{
	if (outer.empty() || name.empty())
	{
		return outer.empty() ? name : outer;
	}
	return outer + "::" + name;
}

struct Head
{
	std::string name;
	bool marked = false;
	bool specialization = false;
	std::vector<std::string> bases;
	bool has_virtual_base = false;
};

class Parser
{
public:
	Parser(const std::vector<Token>& tokens,
	       const std::string& file,
	       const std::set<std::string>& ignored_macros,
	       Diagnostics& diagnostics)
	    : tokens_(tokens),
	      file_(file),
	      ignored_macros_(ignored_macros),
	      diagnostics_(diagnostics)
	{
	}

	std::vector<RecordType> Run()
	{
		ParseDeclarations(Scope{});
		CheckConditionRedefinitions();
		return std::move(types_);
	}

private:
	void Error(const Token& at, const char* code, std::string message) const
	{
		diagnostics_.Error(file_, at.line, at.column, code, std::move(message));
	}

	bool Is(std::size_t k, std::string_view s) const
	{
		return k < tokens_.size() && tokens_[k].Is(s);
	}

	std::size_t SkipGroup(std::size_t open) const
	{
		int depth = 0;
		for (std::size_t k = open; k < tokens_.size(); ++k)
		{
			if (IsOpen(tokens_[k]))
			{
				++depth;
			}
			else if (IsClose(tokens_[k]) && --depth == 0)
			{
				return k + 1;
			}
		}
		return tokens_.size();
	}

	std::size_t SkipAngles(std::size_t open) const
	{
		int depth = 0;
		for (std::size_t k = open; k < tokens_.size(); ++k)
		{
			const Token& t = tokens_[k];
			if (t.Is("("))
			{
				k = SkipGroup(k) - 1;
			}
			else if (t.Is("<"))
			{
				++depth;
			}
			else if (t.Is(">") && --depth == 0)
			{
				return k + 1;
			}
			else if (t.Is(";") || t.Is("{"))
			{
				return k;
			}
		}
		return tokens_.size();
	}

	// ; か対応の取れた } の次まで進める。
	[[nodiscard]] std::size_t SkipStatement(std::size_t k) const
	{
		while (k < tokens_.size())
		{
			const Token& t = tokens_[k];
			if (t.Is(";"))
			{
				return k + 1;
			}
			if (t.Is("}"))
			{
				return k;
			}
			k = IsOpen(t) ? SkipGroup(k) : k + 1;
		}
		return k;
	}

	void RecordDirective(std::size_t k)
	{
		const std::string name = DirectiveName(tokens_[k]);
		if (name != "define" && name != "undef")
		{
			return;
		}
		Diagnostics ignored;
		const std::vector<Token> words =
		    Lex(tokens_[k].text, file_, ignored, false);
		if (words.size() >= 2)
		{
			redefinitions_.emplace_back(words[1].text, k);
		}
	}

	void RecordConditionNames(std::size_t k)
	{
		Diagnostics ignored;
		const std::vector<Token> words =
		    Lex(tokens_[k].text, file_, ignored, false);
		for (std::size_t w = 1; w < words.size(); ++w)
		{
			if (words[w].IsIdentifier() && words[w].text != "defined")
			{
				condition_uses_.try_emplace(words[w].text, k);
			}
		}
	}

	// 型の中の #if に使う名前を、型のあとで #define・#undef し直すと、
	// 生成物 (元のヘッダーのあとで読まれる) で条件が変わってしまう。
	void CheckConditionRedefinitions()
	{
		for (const auto& [name, position] : redefinitions_)
		{
			const auto use = condition_uses_.find(name);
			if (use != condition_uses_.end() && use->second < position)
			{
				Error(tokens_[position], "AS0105",
				      "'" + name +
				          "' is used in #if inside a serialized type and is "
				          "redefined after it");
			}
		}
	}

	void ParseDeclarations(const Scope& scope)
	{
		std::optional<std::string> pending_template;
		while (i_ < tokens_.size())
		{
			const Token& t = tokens_[i_];
			if (t.kind == TokenKind::kDirective)
			{
				RecordDirective(i_);
				++i_;
				continue;
			}
			if (t.Is("}"))
			{
				++i_;
				return;
			}
			if (t.Is(";") || t.Is("{"))
			{
				pending_template.reset();
				i_ = t.Is(";") ? i_ + 1 : SkipGroup(i_);
				continue;
			}
			if (t.Is("(") || t.Is("["))
			{
				i_ = SkipGroup(i_);
				continue;
			}
			if (t.IsIdentifier("namespace"))
			{
				ParseNamespace(scope);
				continue;
			}
			if (t.IsIdentifier("extern") && i_ + 2 < tokens_.size() &&
			    tokens_[i_ + 1].kind == TokenKind::kString && Is(i_ + 2, "{"))
			{
				i_ += 3;
				ParseDeclarations(scope);
				continue;
			}
			if (t.IsIdentifier("template"))
			{
				if (Is(i_ + 1, "<"))
				{
					const std::size_t end = SkipAngles(i_ + 1);
					pending_template = Join(std::vector<Token>(
					    tokens_.begin() + static_cast<std::ptrdiff_t>(i_ + 2),
					    tokens_.begin() + static_cast<std::ptrdiff_t>(
					                          std::max(end, i_ + 3) - 1)));
					i_ = end;
				}
				else
				{
					++i_;
				}
				continue;
			}
			if (t.IsIdentifier("enum"))
			{
				pending_template.reset();
				i_ = SkipStatement(i_);
				continue;
			}
			if (t.IsIdentifier("struct") || t.IsIdentifier("class") ||
			    t.IsIdentifier("union"))
			{
				ParseClass(scope, pending_template);
				pending_template.reset();
				continue;
			}
			++i_;
		}
	}

	void ParseNamespace(const Scope& scope)
	{
		std::string name;
		std::size_t k = i_ + 1;
		for (; k < tokens_.size(); ++k)
		{
			const Token& t = tokens_[k];
			if (t.Is("{") || t.Is("=") || t.Is(";"))
			{
				break;
			}
			if (t.Is("[") && Is(k + 1, "["))
			{
				k = SkipGroup(k) - 1;
				continue;
			}
			if (t.IsIdentifier() && !t.IsIdentifier("inline"))
			{
				name = Qualify(name, t.text);
			}
		}
		if (!Is(k, "{"))
		{
			i_ = SkipStatement(i_);
			return;
		}
		Scope child = scope;
		child.namespace_name = Qualify(scope.namespace_name, name);
		child.anonymous = scope.anonymous || name.empty();
		i_ = k + 1;
		ParseDeclarations(child);
	}

	[[nodiscard]] Head ParseHead(std::size_t begin, std::size_t end) const
	{
		Head head;
		std::vector<const Token*> raw;
		for (std::size_t k = begin; k < end; ++k)
		{
			raw.push_back(&tokens_[k]);
		}
		std::vector<const Token*> tokens;
		const std::vector<const Token*> stripped =
		    StripDecorations(raw, nullptr);
		for (std::size_t k = 0; k < stripped.size(); ++k)
		{
			const Token& t = *stripped[k];
			if (t.IsIdentifier("AUTO_SERIAL"))
			{
				head.marked = true;
				continue;
			}
			if (t.IsIdentifier("AUTO_SERIAL_EVOLVING"))
			{
				Error(t, "AS0016",
				      "AUTO_SERIAL_EVOLVING was merged into AUTO_SERIAL; "
				      "write AUTO_SERIAL instead");
				head.marked = true;
				continue;
			}
			if (t.IsIdentifier() && k + 1 < stripped.size() &&
			    stripped[k + 1]->Is("(") && IsUpperCaseName(t.text))
			{
				k = MatchGroup(stripped, k + 1);
				continue;
			}
			tokens.push_back(&t);
		}
		std::size_t colon = tokens.size();
		int angle = 0;
		for (std::size_t k = 0; k < tokens.size(); ++k)
		{
			if (tokens[k]->Is("<"))
			{
				++angle;
			}
			else if (tokens[k]->Is(">"))
			{
				--angle;
			}
			else if (tokens[k]->Is(":") && angle == 0)
			{
				colon = k;
				break;
			}
		}
		for (std::size_t k = 0; k < colon; ++k)
		{
			const Token& t = *tokens[k];
			if (t.Is("<"))
			{
				head.specialization = true;
				break;
			}
			if (t.IsIdentifier() && !t.IsIdentifier("final") &&
			    !t.IsIdentifier("sealed"))
			{
				head.name = t.text;
			}
		}
		std::size_t part = colon + 1;
		angle = 0;
		int depth = 0;
		for (std::size_t k = colon + 1; k <= tokens.size(); ++k)
		{
			if (k < tokens.size())
			{
				const Token& t = *tokens[k];
				angle += t.Is("<") ? 1 : t.Is(">") ? -1 : 0;
				depth += IsOpen(t) ? 1 : IsClose(t) ? -1 : 0;
				if (!t.Is(",") || angle != 0 || depth != 0)
				{
					continue;
				}
			}
			std::size_t first = part;
			while (first < k && (tokens[first]->IsIdentifier("public") ||
			                     tokens[first]->IsIdentifier("protected") ||
			                     tokens[first]->IsIdentifier("private") ||
			                     tokens[first]->IsIdentifier("virtual")))
			{
				head.has_virtual_base = head.has_virtual_base ||
				                        tokens[first]->IsIdentifier("virtual");
				++first;
			}
			if (first < k)
			{
				head.bases.push_back(JoinRange(tokens, first, k));
			}
			part = k + 1;
		}
		return head;
	}

	// 型の定義を読む。i_ は struct・class・union を指す。
	// 閉じの } のあとに宣言子 (struct X {...} x;) があれば true。
	bool ParseClass(const Scope& scope,
	                const std::optional<std::string>& template_parameters)
	{
		const std::size_t keyword = i_;
		std::size_t j = i_ + 1;
		while (j < tokens_.size())
		{
			const Token& t = tokens_[j];
			if (t.Is("{") || t.Is(";") || t.Is("}") || t.Is("="))
			{
				break;
			}
			if (t.Is("["))
			{
				j = SkipGroup(j);
				continue;
			}
			if (t.Is("<"))
			{
				j = SkipAngles(j);
				continue;
			}
			if (t.Is("("))
			{
				const Token& before = tokens_[j - 1];
				if (TakesParenthesizedOperand(before) ||
				    (before.IsIdentifier() && IsUpperCaseName(before.text)))
				{
					j = SkipGroup(j);
					continue;
				}
				break;
			}
			++j;
		}
		if (!Is(j, "{"))
		{
			i_ = SkipStatement(i_);
			return false;
		}
		const Head head = ParseHead(keyword + 1, j);
		const Token& at = tokens_[keyword];
		if (head.name.empty())
		{
			i_ = SkipStatement(SkipGroup(j));
			return true;
		}
		i_ = j + 1;
		if (head.marked)
		{
			if (scope.anonymous)
			{
				Error(at, "AS0010",
				      "'" + head.name +
				          "' is in an anonymous namespace; it cannot be named "
				          "from the generated header");
			}
			else if (scope.in_template)
			{
				Error(at, "AS0015",
				      "'" + head.name +
				          "' is nested in a class template, which is not "
				          "supported");
			}
			else if (head.specialization)
			{
				Error(at, "AS0014",
				      "explicit or partial specializations cannot be marked");
			}
			RecordType record;
			record.name = head.name;
			record.namespace_name = scope.namespace_name;
			record.class_path = scope.class_path;
			record.bases = head.bases;
			record.line = at.line;
			record.column = at.column;
			if (template_parameters)
			{
				SetTemplate(record, *template_parameters);
			}
			record.has_virtual = head.has_virtual_base;
			ParseMarkedBody(record, at.IsIdentifier("class"));
			types_.push_back(std::move(record));
		}
		else
		{
			Scope child = scope;
			child.class_path = Qualify(scope.class_path, head.name);
			child.in_template =
			    scope.in_template || template_parameters.has_value();
			ParseDeclarations(child);
		}
		const bool declarators = i_ < tokens_.size() && !Is(i_, ";");
		i_ = SkipStatement(i_);
		return declarators;
	}

	void SetTemplate(RecordType& record, const std::string& parameters)
	{
		Diagnostics ignored;
		const std::vector<Token> tokens =
		    Lex(parameters, file_, ignored, false);
		std::vector<Token> kept;
		std::vector<std::string> names;
		std::size_t part = 0;
		int depth = 0;
		for (std::size_t k = 0; k <= tokens.size(); ++k)
		{
			if (k < tokens.size())
			{
				const Token& t = tokens[k];
				depth += t.Is("<") || IsOpen(t) ? 1 : 0;
				depth -= t.Is(">") || IsClose(t) ? 1 : 0;
				if (!t.Is(",") || depth != 0)
				{
					continue;
				}
			}
			std::size_t end = part;
			while (end < k && !(tokens[end].Is("=")))
			{
				++end;
			}
			bool pack = false;
			std::string name;
			for (std::size_t w = part; w < end; ++w)
			{
				pack = pack || tokens[w].Is("...");
				if (tokens[w].IsIdentifier())
				{
					name = tokens[w].text;
				}
			}
			if (!kept.empty())
			{
				Token comma;
				comma.text = ",";
				kept.push_back(comma);
			}
			kept.insert(kept.end(),
			            tokens.begin() + static_cast<std::ptrdiff_t>(part),
			            tokens.begin() + static_cast<std::ptrdiff_t>(end));
			names.push_back(pack ? name + "..." : name);
			part = k + 1;
		}
		record.template_parameters = Join(kept);
		for (const std::string& name : names)
		{
			record.template_arguments +=
			    (record.template_arguments.empty() ? "" : ", ") + name;
		}
	}

	void ParseMarkedBody(RecordType& record, bool is_class)
	{
		bool is_private = is_class;
		int condition_depth = 0;
		Scope nested;
		nested.namespace_name = record.namespace_name;
		nested.class_path = Qualify(record.class_path, record.name);
		nested.in_template = record.is_template();
		while (i_ < tokens_.size())
		{
			const Token& t = tokens_[i_];
			if (t.kind == TokenKind::kDirective)
			{
				const std::string name = DirectiveName(t);
				if (IsConditionalDirective(name))
				{
					Entry entry;
					entry.kind = Entry::Kind::kDirective;
					entry.directive = "#" + t.text;
					record.entries.push_back(std::move(entry));
					record.has_conditional = true;
					if (name == "if" || name == "ifdef" || name == "ifndef")
					{
						++condition_depth;
					}
					else if (name == "endif" && --condition_depth < 0)
					{
						Error(t, "AS0106",
						      "#endif without #if inside the type");
						condition_depth = 0;
					}
					RecordConditionNames(i_);
				}
				else
				{
					RecordDirective(i_);
				}
				++i_;
				continue;
			}
			if (t.Is("}"))
			{
				++i_;
				break;
			}
			if (t.Is(";"))
			{
				++i_;
				continue;
			}
			if ((t.IsIdentifier("public") || t.IsIdentifier("private") ||
			     t.IsIdentifier("protected")) &&
			    Is(i_ + 1, ":"))
			{
				is_private = !t.IsIdentifier("public");
				i_ += 2;
				continue;
			}
			if (t.IsIdentifier("AUTO_SERIAL_FRIEND") ||
			    (t.IsIdentifier() && ignored_macros_.contains(t.text)))
			{
				record.has_friend =
				    record.has_friend || t.IsIdentifier("AUTO_SERIAL_FRIEND");
				++i_;
				if (Is(i_, "("))
				{
					i_ = SkipGroup(i_);
				}
				if (Is(i_, ";"))
				{
					++i_;
				}
				continue;
			}
			if (t.IsIdentifier("struct") || t.IsIdentifier("class") ||
			    t.IsIdentifier("union") || t.IsIdentifier("enum"))
			{
				if (ParseNestedType(record, nested))
				{
					continue;
				}
			}
			if (t.IsIdentifier("template"))
			{
				std::size_t k = i_ + 1;
				if (Is(k, "<"))
				{
					k = SkipAngles(k);
				}
				i_ = k;
				CollectStatement(record);
				continue;
			}
			const auto [begin, end] = CollectStatement(record);
			Classify(record, begin, end, is_private);
		}
		if (record.is_template() && !record.has_friend)
		{
			for (const Entry& entry : record.entries)
			{
				if (entry.kind == Entry::Kind::kField &&
				    entry.field.is_private && !entry.field.skipped)
				{
					diagnostics_.Error(
					    file_, entry.field.line, entry.field.column, "AS0013",
					    "private member '" + entry.field.name +
					        "' of a class template needs "
					        "AUTO_SERIAL_FRIEND(" +
					        record.name + "<" + record.template_arguments +
					        ">) in the type");
					break;
				}
			}
		}
		if (condition_depth != 0)
		{
			diagnostics_.Error(file_, record.line, record.column, "AS0106",
			                   "unbalanced #if inside '" + record.name + "'");
		}
	}

	// 型の中の struct・class・union・enum の定義を読む。
	// 定義でなければ (struct Foo* p; など) false を返し、文として読ませる。
	bool ParseNestedType(RecordType& record, const Scope& nested)
	{
		const Token& keyword = tokens_[i_];
		std::size_t k = i_ + 1;
		while (k < tokens_.size() && !Is(k, "{") && !Is(k, ";") &&
		       !Is(k, "(") && !Is(k, "=") && !Is(k, "}"))
		{
			k = Is(k, "[") ? SkipGroup(k) : Is(k, "<") ? SkipAngles(k) : k + 1;
		}
		if (!Is(k, "{"))
		{
			return false;
		}
		if (keyword.IsIdentifier("enum"))
		{
			i_ = SkipGroup(k);
			if (!Is(i_, ";"))
			{
				Error(keyword, "AS0208",
				      "declare members of an enum defined in place separately");
				record.has_unknown = true;
			}
			i_ = SkipStatement(i_);
			return true;
		}
		if (ParseHead(i_ + 1, k).name.empty())
		{
			Error(keyword, "AS0207",
			      "anonymous struct and union members are not supported");
			record.has_unknown = true;
			i_ = SkipStatement(SkipGroup(k));
			return true;
		}
		if (ParseClass(nested, std::nullopt))
		{
			Error(keyword, "AS0208",
			      "declare members of a type defined in place separately");
			record.has_unknown = true;
		}
		return true;
	}

	// 1 つの文を、; か関数の本体の } まで集める。返すのは [begin, end)。
	std::pair<std::size_t, std::size_t> CollectStatement(RecordType& record)
	{
		const std::size_t begin = i_;
		std::size_t k = i_;
		while (k < tokens_.size())
		{
			const Token& t = tokens_[k];
			if (t.kind == TokenKind::kDirective)
			{
				if (IsConditionalDirective(DirectiveName(t)))
				{
					Error(t, "AS0104",
					      "#" + DirectiveName(t) +
					          " splits a declaration inside '" + record.name +
					          "'");
				}
				RecordDirective(k);
				++k;
				continue;
			}
			if (t.Is(";"))
			{
				i_ = k + 1;
				return {begin, k};
			}
			if (t.Is("}"))
			{
				Error(tokens_[begin], "AS0200",
				      "missing ';' after declaration");
				i_ = k;
				return {begin, k};
			}
			if ((t.IsIdentifier("public") || t.IsIdentifier("private") ||
			     t.IsIdentifier("protected")) &&
			    Is(k + 1, ":") && k > begin)
			{
				Error(tokens_[begin], "AS0201",
				      "unknown macro '" + tokens_[begin].text +
				          "' (use --ignore-macro " + tokens_[begin].text +
				          " if it declares no members)");
				record.has_unknown = true;
				i_ = k;
				return {k, k};
			}
			if (t.Is("{") && IsFunctionBody(begin, k))
			{
				i_ = SkipGroup(k);
				return {begin, k};
			}
			k = IsOpen(t) ? SkipGroup(k) : k + 1;
		}
		i_ = k;
		return {begin, k};
	}

	std::vector<const Token*> Pointers(std::size_t begin, std::size_t end) const
	{
		std::vector<const Token*> result;
		for (std::size_t k = begin; k < end; ++k)
		{
			if (tokens_[k].kind != TokenKind::kDirective)
			{
				result.push_back(&tokens_[k]);
			}
		}
		return result;
	}

	// tokens_[brace] の { が関数の本体か (メンバーの {} 初期化ではないか)。
	bool IsFunctionBody(std::size_t begin, std::size_t brace) const
	{
		const std::vector<const Token*> tokens =
		    StripDecorations(Pointers(begin, brace), nullptr);
		if (tokens.empty())
		{
			return false;
		}
		if (tokens[0]->IsIdentifier("template") || tokens[0]->Is("~") ||
		    std::any_of(tokens.begin(), tokens.end(), [](const Token* t)
		                { return t->IsIdentifier("operator"); }))
		{
			return true;
		}
		const std::size_t start = DeclarationStart(tokens);
		if (FindParameterList(tokens, start) == kNone)
		{
			return false;
		}
		static const std::set<std::string> kBeforeBody = {
		    ")",     "}",        ">",        "const",   "override",
		    "final", "noexcept", "volatile", "mutable", "try"};
		const Token& before = *tokens.back();
		if (kBeforeBody.contains(before.text))
		{
			return true;
		}
		return std::any_of(tokens.begin(), tokens.end(),
		                   [](const Token* t) { return t->Is("->"); });
	}

	void Classify(RecordType& record,
	              std::size_t begin,
	              std::size_t end,
	              bool is_private)
	{
		bool skipped = false;
		std::vector<const Token*> tokens =
		    StripDecorations(Pointers(begin, end), &skipped);
		if (tokens.empty())
		{
			return;
		}
		static const std::set<std::string> kNotMembers = {
		    "static",        "using",        "typedef",   "friend",
		    "static_assert", "template",     "constexpr", "consteval",
		    "constinit",     "inline",       "explicit",  "virtual",
		    "operator",      "thread_local", "extern",    "~",
		    "concept"};
		bool has_virtual = false;
		bool not_member = false;
		for (const Token* t : tokens)
		{
			has_virtual = has_virtual || t->IsIdentifier("virtual");
			not_member =
			    not_member || t->IsIdentifier("static") ||
			    t->IsIdentifier("operator") || t->IsIdentifier("typedef") ||
			    t->IsIdentifier("friend") || t->IsIdentifier("thread_local");
		}
		record.has_virtual = record.has_virtual || has_virtual;
		if (tokens[0]->IsIdentifier("mutable"))
		{
			tokens.erase(tokens.begin());
		}
		const std::size_t start = DeclarationStart(tokens);
		const std::size_t parameters = FindParameterList(tokens, start);
		const bool first_not_member = kNotMembers.contains(tokens[0]->text);
		if (first_not_member || not_member)
		{
			if (parameters != kNone && parameters > 0 &&
			    tokens[parameters - 1]->text == record.name)
			{
				record.has_constructor = true;
			}
			record.has_constructor =
			    record.has_constructor || tokens[0]->IsIdentifier("explicit");
			return;
		}
		if (parameters != kNone)
		{
			ClassifyFunction(record, tokens, start, parameters, skipped);
			return;
		}
		ClassifyFields(record, tokens, start, is_private, skipped);
	}

	void ClassifyFunction(RecordType& record,
	                      const std::vector<const Token*>& tokens,
	                      std::size_t start,
	                      std::size_t parameters,
	                      bool skipped)
	{
		const Token& at = *tokens[start];
		if (parameters == start)
		{
			Error(at, "AS0200", "cannot read this declaration");
			record.has_unknown = true;
			return;
		}
		const Token& name = *tokens[parameters - 1];
		std::size_t inside = parameters + 1;
		while (inside + 1 < tokens.size() && tokens[inside]->IsIdentifier() &&
		       tokens[inside + 1]->Is("::"))
		{
			inside += 2;
		}
		const bool pointer_declarator =
		    inside < tokens.size() &&
		    (tokens[inside]->Is("*") || tokens[inside]->Is("&") ||
		     tokens[inside]->Is("&&") || tokens[inside]->Is("^"));
		if (pointer_declarator)
		{
			record.has_unknown = true;
			if (!skipped)
			{
				Error(at, "AS0204",
				      "function pointer members are not supported; mark it "
				      "AUTO_SERIAL_SKIP");
			}
			return;
		}
		if (name.text == record.name)
		{
			record.has_constructor = true;
			return;
		}
		if (parameters - 1 == start && name.IsIdentifier())
		{
			Error(at, "AS0201",
			      "unknown macro '" + name.text + "' (use --ignore-macro " +
			          name.text + " if it declares no members)");
			record.has_unknown = true;
		}
	}

	void ClassifyFields(RecordType& record,
	                    const std::vector<const Token*>& tokens,
	                    std::size_t start,
	                    bool is_private,
	                    bool skipped)
	{
		// , で宣言子に分ける。初期化子の中の < > は型を知らないと
		// template かどうか分からないので、, と並ぶとエラーにする。
		std::vector<std::vector<const Token*>> parts(1);
		bool in_initializer = false;
		bool angle_in_initializer = false;
		int angle = 0;
		int depth = 0;
		for (std::size_t k = start; k < tokens.size(); ++k)
		{
			const Token& t = *tokens[k];
			if (depth == 0)
			{
				if (!in_initializer)
				{
					if (t.Is("<") && k > start && tokens[k - 1]->IsIdentifier())
					{
						++angle;
					}
					else if (t.Is(">") && angle > 0)
					{
						--angle;
					}
					else if (angle == 0 &&
					         (t.Is("=") || t.Is("{") || t.Is(":")))
					{
						in_initializer = true;
					}
				}
				else if (t.Is("<") || t.Is(">"))
				{
					angle_in_initializer = true;
				}
				if (t.Is(",") && angle == 0)
				{
					if (angle_in_initializer)
					{
						Error(*tokens[start], "AS0202",
						      "cannot tell '<' and '>' in an initializer from "
						      "template arguments; declare the members "
						      "separately");
						record.has_unknown = true;
						return;
					}
					parts.emplace_back();
					in_initializer = false;
					continue;
				}
			}
			depth += IsOpen(t) ? 1 : IsClose(t) ? -1 : 0;
			parts.back().push_back(&t);
		}
		bool base_const = false;
		for (std::size_t p = 0; p < parts.size(); ++p)
		{
			const std::vector<const Token*>& part = parts[p];
			std::size_t name = kNone;
			std::size_t declarator_end = part.size();
			bool bit_field = false;
			int part_angle = 0;
			for (std::size_t k = 0; k < part.size(); ++k)
			{
				const Token& t = *part[k];
				if (t.Is("<") && k > 0 && part[k - 1]->IsIdentifier())
				{
					++part_angle;
				}
				else if (t.Is(">") && part_angle > 0)
				{
					--part_angle;
				}
				else if (part_angle == 0 &&
				         (t.Is("=") || t.Is("{") || t.Is(":") || t.Is("[")))
				{
					declarator_end = k;
					bit_field = t.Is(":");
					break;
				}
			}
			for (std::size_t k = declarator_end; k-- > 0;)
			{
				if (part[k]->IsIdentifier() && !IsTypeKeyword(*part[k]))
				{
					name = k;
				}
				break;
			}
			if (name == kNone || (p == 0 && name == 0 && start == 0))
			{
				if (bit_field)
				{
					continue;
				}
				Error(part.empty() ? *tokens[start] : *part[0], "AS0200",
				      "cannot read this declaration");
				record.has_unknown = true;
				continue;
			}
			const Token& at = *part[name];
			if (name > 0 && part[name - 1]->Is("::"))
			{
				Error(at, "AS0200", "cannot read this declaration");
				record.has_unknown = true;
				continue;
			}
			bool reference = false;
			std::size_t last_pointer = kNone;
			bool const_before_pointer = false;
			bool const_after_pointer = false;
			int type_angle = 0;
			for (std::size_t k = 0; k < name; ++k)
			{
				const Token& t = *part[k];
				if (t.Is("<"))
				{
					++type_angle;
				}
				else if (t.Is(">"))
				{
					--type_angle;
				}
				if (type_angle != 0)
				{
					continue;
				}
				reference = reference || t.Is("&") || t.Is("&&");
				if (t.Is("*"))
				{
					last_pointer = k;
					const_after_pointer = false;
				}
				else if (t.IsIdentifier("const"))
				{
					(last_pointer == kNone ? const_before_pointer
					                       : const_after_pointer) = true;
				}
			}
			if (p == 0)
			{
				base_const = const_before_pointer;
			}
			const bool is_const = last_pointer == kNone
			                          ? base_const || const_before_pointer
			                          : const_after_pointer;
			if (!skipped)
			{
				if (reference)
				{
					Error(
					    at, "AS0205",
					    "reference member '" + at.text +
					        "' cannot be read into; mark it AUTO_SERIAL_SKIP");
				}
				else if (is_const)
				{
					Error(
					    at, "AS0206",
					    "const member '" + at.text +
					        "' cannot be read into; mark it AUTO_SERIAL_SKIP");
				}
				else if (bit_field)
				{
					Error(at, "AS0209",
					      "bit-field '" + at.text +
					          "' cannot be bound to a reference; mark it "
					          "AUTO_SERIAL_SKIP");
				}
			}
			Entry entry;
			entry.field.name = at.text;
			entry.field.is_private = is_private;
			entry.field.skipped = skipped;
			entry.field.line = at.line;
			entry.field.column = at.column;
			record.has_private = record.has_private || is_private;
			record.entries.push_back(std::move(entry));
		}
	}

	const std::vector<Token>& tokens_;
	const std::string& file_;
	const std::set<std::string>& ignored_macros_;
	Diagnostics& diagnostics_;
	std::size_t i_ = 0;
	std::vector<RecordType> types_;
	std::vector<std::pair<std::string, std::size_t>> redefinitions_;
	std::map<std::string, std::size_t> condition_uses_;
};

}  // namespace

std::string RecordType::QualifiedName() const
{
	return Qualify(Qualify(namespace_name, class_path), name);
}

bool RecordType::IsKnownAggregate() const
{
	return !has_private && !has_constructor && !has_virtual && !has_unknown &&
	       !has_conditional && bases.empty() && !is_template();
}

std::vector<RecordType> Parse(const std::vector<Token>& tokens,
                              const std::string& file,
                              const std::set<std::string>& ignored_macros,
                              Diagnostics& diagnostics)
{
	return Parser(tokens, file, ignored_macros, diagnostics).Run();
}

const std::set<std::string>& DefaultIgnoredMacros()
{
	static const std::set<std::string> kMacros = {
	    "Q_OBJECT",
	    "Q_GADGET",
	    "Q_ENUM",
	    "Q_FLAG",
	    "Q_PROPERTY",
	    "Q_INTERFACES",
	    "Q_CLASSINFO",
	    "Q_DISABLE_COPY",
	    "Q_DISABLE_COPY_MOVE",
	    "Q_DECLARE_PRIVATE",
	    "Q_DECLARE_PUBLIC",
	    "DISALLOW_COPY_AND_ASSIGN",
	    "DISALLOW_IMPLICIT_CONSTRUCTORS",
	    "GTEST_DISALLOW_COPY_AND_ASSIGN_",
	    "FRIEND_TEST",
	    "GENERATED_BODY",
	    "GENERATED_UCLASS_BODY",
	};
	return kMacros;
}

}  // namespace auto_serial_gen
