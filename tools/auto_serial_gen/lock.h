#ifndef AUTO_SERIAL_GEN_LOCK_H_
#define AUTO_SERIAL_GEN_LOCK_H_

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/parser.h"

namespace auto_serial_gen
{

// 印を付けた型のメンバーの番号 (auto_serial.lock)。
// 1 行に「型 メンバー 番号」、消したメンバーは最後に retired を付ける。
// 基底クラスにも同じ並びで番号を振り、メンバーの場所に BaseKey を書く。
// 継承に関わる型には、型そのものの番号も「型 @ 番号」の行で振る。
// 型の番号は lock 全体の通し番号で、std::unique_ptr<基底> のデータに入る。
// 型がなくなっても行を残す。番号は二度と使わない。
class Lock
{
public:
	// 書式が壊れているか、型の番号が重なっていれば false。
	bool Load(std::string_view text,
	          const std::string& file,
	          Diagnostics& diagnostics);

	// 基底クラスを lock に書くときの名前。":" を付けてメンバーと分け、
	// 空白を除く ("Base<int, 2>" は ":Base<int,2>")。
	static std::string BaseKey(const std::string& base);

	// 型の今の基底クラスとメンバーに合わせて、増えたものに番号を振り、
	// 消えたものを引退させる。
	void Update(const RecordType& type);

	// まだ番号のない型に、名前の順に番号を振る。
	void NumberTypes(const std::set<std::string>& types);

	std::optional<int> TypeIdOf(const std::string& type) const;

	std::optional<int> IdOf(const std::string& type,
	                        const std::string& field) const;

	std::string Serialize() const;

private:
	struct Entry
	{
		std::string field;
		int id = 0;
		bool retired = false;
	};
	std::map<std::string, std::vector<Entry>> types_;
	std::map<std::string, int> type_ids_;
};

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_LOCK_H_
