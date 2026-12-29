#ifndef AUTO_SERIAL_GEN_HIERARCHY_H_
#define AUTO_SERIAL_GEN_HIERARCHY_H_

#include <map>
#include <set>
#include <string>
#include <vector>

#include "auto_serial_gen/parser.h"

namespace auto_serial_gen
{

// 印を付けた型どうしの継承。std::unique_ptr<基底> で派生クラスを
// 読み書きするための一覧と、型の名前を生成物に書く型を決める。
//
// 基底クラスの名前は、書いてあるとおりの名前を、型のある名前空間から外へ
// 順に探して解決する。using で付けた別名は解決できない。
class Hierarchy
{
public:
	struct DerivedType
	{
		// "game::Boss"
		std::string name;
		std::filesystem::path header;
	};

	explicit Hierarchy(const std::vector<ParsedHeader>& headers);

	// 型の名前を生成物に書く型。基底クラスか派生クラスか仮想関数がある型で、
	// クラステンプレートは除く。
	const std::set<std::string>& named() const { return named_; }

	// 孫まで含む派生クラス。名前の順。クラステンプレートは除くが、
	// クラステンプレートを通して継承した型は含む。なければ空。
	const std::vector<DerivedType>& DerivedOf(const std::string& type) const;

private:
	std::set<std::string> named_;
	std::map<std::string, std::vector<DerivedType>> derived_;
};

}  // namespace auto_serial_gen

#endif  // AUTO_SERIAL_GEN_HIERARCHY_H_
