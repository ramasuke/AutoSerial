#include "auto_serial_gen/preprocessor.h"

#include <cctype>
#include <cstddef>
#include <deque>
#include <map>
#include <optional>

#include "auto_serial_gen/lexer.h"

namespace auto_serial_gen
{
namespace
{

struct Macro
{
	bool function_like = false;
	std::vector<std::string> parameters;
	bool variadic = false;
	std::vector<Token> body;
};

std::string Quote(const std::vector<Token>& tokens)
{
	std::string text = "\"";
	for (const char c : Join(tokens))
	{
		if (c == '"' || c == '\\')
		{
			text += '\\';
		}
		text += c;
	}
	return text + '"';
}

class Preprocessor
{
public:
	Preprocessor(const std::string& file, Diagnostics& diagnostics)
	    : file_(file), diagnostics_(diagnostics)
	{
	}

	std::vector<Token> Expand(std::deque<Token> work)
	{
		std::vector<Token> out;
		while (!work.empty())
		{
			Token token = std::move(work.front());
			work.pop_front();
			if (token.kind == TokenKind::kDirective)
			{
				HandleDirective(token, out);
				continue;
			}
			const auto found = token.IsIdentifier() &&
			                           !token.text.starts_with("AUTO_SERIAL") &&
			                           !token.hidden.contains(token.text)
			                       ? macros_.find(token.text)
			                       : macros_.end();
			if (found == macros_.end())
			{
				out.push_back(std::move(token));
				continue;
			}
			const Macro& macro = found->second;
			std::vector<std::vector<Token>> arguments;
			if (macro.function_like)
			{
				if (work.empty() || !work.front().Is("("))
				{
					out.push_back(std::move(token));
					continue;
				}
				std::optional<std::vector<std::vector<Token>>> collected =
				    CollectArguments(work, macro, token);
				if (!collected)
				{
					continue;
				}
				arguments = std::move(*collected);
			}
			std::vector<Token> replacement =
			    Substitute(found->first, macro, arguments, token);
			for (auto it = replacement.rbegin(); it != replacement.rend(); ++it)
			{
				work.push_front(std::move(*it));
			}
		}
		return out;
	}

private:
	void Error(const Token& at, const char* code, std::string message)
	{
		diagnostics_.Error(file_, at.line, at.column, code, std::move(message));
	}

	std::optional<std::vector<std::vector<Token>>> CollectArguments(
	    std::deque<Token>& work, const Macro& macro, const Token& name)
	{
		work.pop_front();
		std::vector<std::vector<Token>> arguments(1);
		int depth = 0;
		bool closed = false;
		while (!work.empty())
		{
			Token token = std::move(work.front());
			work.pop_front();
			if (token.Is(")") && depth == 0)
			{
				closed = true;
				break;
			}
			if (token.Is("(") || token.Is("[") || token.Is("{"))
			{
				++depth;
			}
			else if (token.Is(")") || token.Is("]") || token.Is("}"))
			{
				--depth;
			}
			const bool in_variadic_tail =
			    macro.variadic && arguments.size() >= macro.parameters.size();
			if (token.Is(",") && depth == 0 && !in_variadic_tail)
			{
				arguments.emplace_back();
				continue;
			}
			arguments.back().push_back(std::move(token));
		}
		if (!closed)
		{
			Error(name, "AS0102",
			      "unterminated argument list for macro '" + name.text + "'");
			return std::nullopt;
		}
		if (macro.parameters.empty() && arguments.size() == 1 &&
		    arguments[0].empty())
		{
			arguments.clear();
		}
		if (macro.variadic && arguments.size() + 1 == macro.parameters.size())
		{
			arguments.emplace_back();
		}
		if (arguments.size() != macro.parameters.size())
		{
			Error(name, "AS0103",
			      "macro '" + name.text + "' expects " +
			          std::to_string(macro.parameters.size()) +
			          " arguments, got " + std::to_string(arguments.size()));
			return std::nullopt;
		}
		return arguments;
	}

	std::optional<std::size_t> ParameterIndex(const Macro& macro,
	                                          const Token& token) const
	{
		if (!macro.function_like || !token.IsIdentifier())
		{
			return std::nullopt;
		}
		for (std::size_t k = 0; k < macro.parameters.size(); ++k)
		{
			if (macro.parameters[k] == token.text)
			{
				return k;
			}
		}
		return std::nullopt;
	}

	std::vector<Token> Substitute(
	    const std::string& name,
	    const Macro& macro,
	    const std::vector<std::vector<Token>>& arguments,
	    const Token& at)
	{
		std::vector<Token> result;
		const std::vector<Token>& body = macro.body;
		for (std::size_t k = 0; k < body.size(); ++k)
		{
			const Token& token = body[k];
			if (macro.function_like && token.Is("#") && k + 1 < body.size())
			{
				if (const auto index = ParameterIndex(macro, body[k + 1]))
				{
					Token quoted;
					quoted.kind = TokenKind::kString;
					quoted.text = Quote(arguments[*index]);
					result.push_back(std::move(quoted));
					++k;
					continue;
				}
			}
			if (token.Is("##"))
			{
				Token paste = token;
				paste.paste = true;
				result.push_back(std::move(paste));
				continue;
			}
			if (const auto index = ParameterIndex(macro, token))
			{
				const bool raw = (k > 0 && body[k - 1].Is("##")) ||
				                 (k + 1 < body.size() && body[k + 1].Is("##"));
				if (raw)
				{
					result.insert(result.end(), arguments[*index].begin(),
					              arguments[*index].end());
				}
				else
				{
					std::vector<Token> expanded = Expand(
					    {arguments[*index].begin(), arguments[*index].end()});
					result.insert(result.end(), expanded.begin(),
					              expanded.end());
				}
				continue;
			}
			result.push_back(token);
		}
		result = Paste(std::move(result));
		for (Token& token : result)
		{
			token.line = at.line;
			token.column = at.column;
			token.hidden.insert(at.hidden.begin(), at.hidden.end());
			token.hidden.insert(name);
		}
		return result;
	}

	std::vector<Token> Paste(std::vector<Token> tokens)
	{
		std::vector<Token> result;
		for (std::size_t k = 0; k < tokens.size(); ++k)
		{
			if (!tokens[k].paste)
			{
				result.push_back(std::move(tokens[k]));
				continue;
			}
			if (result.empty() || k + 1 >= tokens.size() || tokens[k + 1].paste)
			{
				continue;
			}
			const std::string text = result.back().text + tokens[k + 1].text;
			Diagnostics ignored;
			std::vector<Token> lexed = Lex(text, file_, ignored, false);
			Token pasted = result.back();
			pasted.text = text;
			if (lexed.size() == 1)
			{
				pasted.kind = lexed[0].kind;
			}
			result.back() = std::move(pasted);
			++k;
		}
		return result;
	}

	void HandleDirective(const Token& directive, std::vector<Token>& out)
	{
		const std::string name = DirectiveName(directive);
		if (IsConditionalDirective(name))
		{
			out.push_back(directive);
			return;
		}
		if (name != "define" && name != "undef")
		{
			return;
		}
		Diagnostics ignored;
		std::vector<Token> tokens = Lex(directive.text, file_, ignored, false);
		if (tokens.size() < 2 || !tokens[1].IsIdentifier())
		{
			Error(directive, "AS0101", "malformed #" + name);
			return;
		}
		out.push_back(directive);
		if (name == "undef")
		{
			macros_.erase(tokens[1].text);
			return;
		}
		Macro macro;
		std::size_t k = 2;
		const bool parenthesis_follows =
		    tokens.size() > 2 && tokens[2].Is("(") &&
		    tokens[2].column ==
		        tokens[1].column + static_cast<int>(tokens[1].text.size());
		if (parenthesis_follows)
		{
			macro.function_like = true;
			for (k = 3; k < tokens.size() && !tokens[k].Is(")"); ++k)
			{
				if (tokens[k].Is("..."))
				{
					macro.variadic = true;
					if (!tokens[k - 1].IsIdentifier())
					{
						macro.parameters.push_back("__VA_ARGS__");
					}
				}
				else if (tokens[k].IsIdentifier())
				{
					macro.parameters.push_back(tokens[k].text);
				}
			}
			if (k >= tokens.size())
			{
				Error(directive, "AS0101", "malformed #define");
				return;
			}
			++k;
		}
		for (; k < tokens.size(); ++k)
		{
			Token token = std::move(tokens[k]);
			token.line = directive.line;
			token.column = directive.column;
			macro.body.push_back(std::move(token));
		}
		macros_[tokens[1].text] = std::move(macro);
	}

	const std::string& file_;
	Diagnostics& diagnostics_;
	std::map<std::string, Macro> macros_;
};

}  // namespace

std::string DirectiveName(const Token& directive)
{
	std::size_t end = 0;
	while (end < directive.text.size() &&
	       (std::isalnum(static_cast<unsigned char>(directive.text[end])) ||
	        directive.text[end] == '_'))
	{
		++end;
	}
	return directive.text.substr(0, end);
}

bool IsConditionalDirective(const std::string& name)
{
	return name == "if" || name == "ifdef" || name == "ifndef" ||
	       name == "elif" || name == "elifdef" || name == "elifndef" ||
	       name == "else" || name == "endif";
}

std::vector<Token> Preprocess(const std::vector<Token>& tokens,
                              const std::string& file,
                              Diagnostics& diagnostics)
{
	return Preprocessor(file, diagnostics)
	    .Expand({tokens.begin(), tokens.end()});
}

}  // namespace auto_serial_gen
