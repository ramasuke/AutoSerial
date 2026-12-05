#ifndef AUTO_SERIAL_GEN_DIAGNOSTIC_H_
#define AUTO_SERIAL_GEN_DIAGNOSTIC_H_

#include <string>
#include <utility>
#include <vector>

namespace auto_serial_gen
{

struct Diagnostic
{
	std::string file;
	int line = 0;
	int column = 0;
	std::string code;
	std::string message;
};

class Diagnostics
{
public:
	void Error(std::string file,
	           int line,
	           int column,
	           std::string code,
	           std::string message)
	{
		list_.push_back({std::move(file), line, column, std::move(code),
		                 std::move(message)});
	}

	const std::vector<Diagnostic>& list() const { return list_; }
	bool HasErrors() const { return !list_.empty(); }

private:
	std::vector<Diagnostic> list_;
};

// MSVC と同じ書式にして、IDE のエラー一覧からその行へ飛べるようにする。
//   boss.h(12,3): error AS0201: ...
inline std::string Format(const Diagnostic& diagnostic)
{
	std::string text = diagnostic.file;
	if (diagnostic.line > 0)
	{
		text += '(' + std::to_string(diagnostic.line) + ',' +
		        std::to_string(diagnostic.column) + ')';
	}
	text += ": error " + diagnostic.code + ": " + diagnostic.message;
	return text;
}

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_DIAGNOSTIC_H_
