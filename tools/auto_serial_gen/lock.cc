#include "auto_serial_gen/lock.h"

#include <algorithm>
#include <set>
#include <sstream>

namespace auto_serial_gen
{
namespace
{

// 型の番号の行で、メンバーの名前の場所に書く印。
constexpr std::string_view kTypeKey = "@";

}  // namespace

bool Lock::Load(std::string_view text,
                const std::string& file,
                Diagnostics& diagnostics)
{
	std::istringstream lines{std::string(text)};
	std::string line;
	int number = 0;
	std::map<int, std::string> type_of_id;
	while (std::getline(lines, line))
	{
		++number;
		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}
		if (line.empty() || line.front() == '#')
		{
			continue;
		}
		std::istringstream words(line);
		std::string type;
		Entry entry;
		std::string state;
		if (!(words >> type >> entry.field >> entry.id) || entry.id <= 0 ||
		    (words >> state && state != "retired"))
		{
			diagnostics.Error(file, number, 1, "AS0300",
			                  "malformed line in the lock file");
			return false;
		}
		entry.retired = state == "retired";
		if (entry.field == kTypeKey)
		{
			if (entry.retired)
			{
				diagnostics.Error(file, number, 1, "AS0300",
				                  "malformed line in the lock file");
				return false;
			}
			// 別々のブランチで型を足してマージすると、番号が重なる。
			const auto [other, added] = type_of_id.emplace(entry.id, type);
			if (!added || !type_ids_.emplace(type, entry.id).second)
			{
				diagnostics.Error(
				    file, number, 1, "AS0301",
				    "type number " + std::to_string(entry.id) + " of '" + type +
				        "' conflicts with another line" +
				        (added ? "" : " ('" + other->second + "')") +
				        "; give the newer type an unused number");
				return false;
			}
			continue;
		}
		types_[type].push_back(std::move(entry));
	}
	return true;
}

std::string Lock::BaseKey(const std::string& base)
{
	return ':' + BaseName(base);
}

void Lock::Update(const RecordType& type)
{
	std::vector<std::string> current;
	for (const std::string& base : type.bases)
	{
		current.push_back(BaseKey(base));
	}
	for (const auto& entry : type.entries)
	{
		if (entry.kind == auto_serial_gen::Entry::Kind::kField &&
		    !entry.field.skipped &&
		    std::ranges::find(current, entry.field.name) == current.end())
		{
			current.push_back(entry.field.name);
		}
	}
	std::vector<Entry>& entries = types_[type.QualifiedName()];
	std::vector<std::string> removed;
	for (const Entry& entry : entries)
	{
		if (!entry.retired &&
		    std::ranges::find(current, entry.field) == current.end())
		{
			removed.push_back(entry.field);
		}
	}
	std::vector<std::string> added;
	for (const std::string& name : current)
	{
		const bool active =
		    std::ranges::any_of(entries, [&](const Entry& e)
		                        { return e.field == name && !e.retired; });
		if (!active)
		{
			added.push_back(name);
		}
	}
	int next = 1;
	for (const Entry& entry : entries)
	{
		next = std::max(next, entry.id + 1);
	}
	for (Entry& entry : entries)
	{
		if (std::ranges::find(removed, entry.field) != removed.end())
		{
			entry.retired = true;
		}
	}
	for (const std::string& name : added)
	{
		entries.push_back({.field = name, .id = next++, .retired = false});
	}
}

void Lock::NumberTypes(const std::set<std::string>& types)
{
	int next = 1;
	for (const auto& [type, id] : type_ids_)
	{
		next = std::max(next, id + 1);
	}
	for (const std::string& type : types)
	{
		if (type_ids_.emplace(type, next).second)
		{
			++next;
		}
	}
}

std::optional<int> Lock::TypeIdOf(const std::string& type) const
{
	const auto found = type_ids_.find(type);
	if (found == type_ids_.end())
	{
		return std::nullopt;
	}
	return found->second;
}

std::optional<int> Lock::IdOf(const std::string& type,
                              const std::string& field) const
{
	const auto found = types_.find(type);
	if (found == types_.end())
	{
		return std::nullopt;
	}
	for (const Entry& entry : found->second)
	{
		if (entry.field == field && !entry.retired)
		{
			return entry.id;
		}
	}
	return std::nullopt;
}

std::string Lock::Serialize() const
{
	std::string text =
	    "# Member numbers of AUTO_SERIAL types, written by "
	    "auto_serial_gen.\n"
	    "# Commit this file. Numbers are never reused.\n";
	std::map<std::string, std::vector<Entry>> types = types_;
	for (const auto& [type, id] : type_ids_)
	{
		types.try_emplace(type);
	}
	for (const auto& [type, entries] : types)
	{
		if (const auto id = TypeIdOf(type))
		{
			text += type + ' ' + std::string(kTypeKey) + ' ' +
			        std::to_string(*id) + '\n';
		}
		std::vector<Entry> sorted = entries;
		std::ranges::sort(
		    sorted, [](const Entry& a, const Entry& b) { return a.id < b.id; });
		for (const auto& [field, id, retired] : sorted)
		{
			text += type + ' ' + field + ' ' + std::to_string(id) +
			        (retired ? " retired\n" : "\n");
		}
	}
	return text;
}

}  // namespace auto_serial_gen
