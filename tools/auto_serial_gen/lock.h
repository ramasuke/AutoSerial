#ifndef AUTO_SERIAL_GEN_LOCK_H_
#define AUTO_SERIAL_GEN_LOCK_H_

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/parser.h"

namespace auto_serial_gen
{

// AUTO_SERIAL の型のメンバーの番号 (auto_serial.lock)。
// 1 行に「型 メンバー 番号」、消したメンバーは最後に retired を付ける。
// 番号は二度と使わない。
class Lock
{
public:
	// 書式が壊れていれば false。
	bool Load(std::string_view text,
	          const std::string& file,
	          Diagnostics& diagnostics);

	// 型の今のメンバーに合わせて、番号を振り、消えたものを引退させる。
	// 消えた名前と増えた名前が同時にあると、改名なのか消したのか
	// 分からないので、accept_removal でなければエラーにする。
	void Update(const RecordType& type,
	            bool accept_removal,
	            const std::string& file,
	            Diagnostics& diagnostics);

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
};

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_LOCK_H_
