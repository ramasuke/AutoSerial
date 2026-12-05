#ifndef AUTO_SERIAL_TESTS_GEN_TEST_UTIL_H_
#define AUTO_SERIAL_TESTS_GEN_TEST_UTIL_H_

#include <string>
#include <string_view>
#include <vector>

#include "auto_serial_gen/diagnostic.h"
#include "auto_serial_gen/parser.h"
#include "auto_serial_gen/run.h"

namespace auto_serial_gen::testing
{

struct Parsed
{
	std::vector<RecordType> types;
	Diagnostics diagnostics;
};

inline Parsed ParseText(std::string_view source,
                        const std::set<std::string>& ignored = {})
{
	Parsed parsed;
	parsed.types = ParseSource(source, "t.h", ignored, parsed.diagnostics);
	return parsed;
}

// メンバーの名前を、SKIP したものを除いて並べる。
inline std::vector<std::string> FieldNames(const RecordType& type)
{
	std::vector<std::string> names;
	for (const Entry& entry : type.entries)
	{
		if (entry.kind == Entry::Kind::kField && !entry.field.skipped)
		{
			names.push_back(entry.field.name);
		}
	}
	return names;
}

inline std::vector<std::string> ErrorCodes(const Diagnostics& diagnostics)
{
	std::vector<std::string> codes;
	for (const Diagnostic& diagnostic : diagnostics.list())
	{
		codes.push_back(diagnostic.code);
	}
	return codes;
}

}  // namespace auto_serial_gen::testing

#endif  // AUTO_SERIAL_TESTS_GEN_TEST_UTIL_H_
