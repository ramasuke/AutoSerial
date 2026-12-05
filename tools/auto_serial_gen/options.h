#ifndef AUTO_SERIAL_GEN_OPTIONS_H_
#define AUTO_SERIAL_GEN_OPTIONS_H_

#include <filesystem>
#include <optional>
#include <ostream>
#include <set>
#include <string>
#include <system_error>
#include <vector>

namespace auto_serial_gen
{

// 作ったあとは変わらない。正しくない組み合わせは Create が拒む。
class Options
{
public:
	// inputs が空なら nullopt。
	static std::optional<Options> Create(
	    std::vector<std::filesystem::path> inputs,
	    std::optional<std::filesystem::path> lock,
	    std::optional<std::filesystem::path> output_directory,
	    std::set<std::string> ignored_macros,
	    bool accept_removal);

	// ファイルかフォルダ。フォルダは中のヘッダーを全部読む。
	const std::vector<std::filesystem::path>& inputs() const { return inputs_; }
	// 省略されていれば、今のフォルダの auto_serial.lock。
	const std::filesystem::path& lock_path() const { return lock_path_; }
	// --output-dir があればそこ、なければ header の隣。どちらも絶対パス。
	std::filesystem::path OutputDirectoryFor(const std::filesystem::path& header,
	                                         std::error_code& error) const;
	// DefaultIgnoredMacros に足す。
	const std::set<std::string>& ignored_macros() const
	{
		return ignored_macros_;
	}
	bool accept_removal() const { return accept_removal_; }

	bool operator==(const Options&) const = default;

private:
	Options(std::vector<std::filesystem::path> inputs,
	        std::filesystem::path lock_path,
	        std::optional<std::filesystem::path> output_directory,
	        std::set<std::string> ignored_macros,
	        bool accept_removal);

	// const にしないのはコピー・ムーブ代入を残すため。setter を置かないので変わらない。
	std::vector<std::filesystem::path> inputs_;
	std::filesystem::path lock_path_;
	std::optional<std::filesystem::path> output_directory_;
	std::set<std::string> ignored_macros_;
	bool accept_removal_;
};

// 引数が正しくなければ、使い方を err に書いて nullopt。
std::optional<Options> ParseArguments(int argument_count,
                                      const char* const* arguments,
                                      std::ostream& err);

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_OPTIONS_H_
