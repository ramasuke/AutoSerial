#include "auto_serial_gen/lock.h"

#include <algorithm>
#include <set>
#include <sstream>

namespace auto_serial_gen
{

bool Lock::Load(std::string_view text,
                const std::string& file,
                Diagnostics& diagnostics)
{
	std::istringstream lines{std::string(text)};
	std::string line;
	int number = 0;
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
		types_[type].push_back(std::move(entry));
	}
	return true;
}

void Lock::Update(const RecordType& type,
                  const bool accept_removal,
                  const std::string& file,
                  Diagnostics& diagnostics)
{
	std::vector<std::string> current;
	for (const auto& entry : type.entries)
	{
		if (entry.kind == auto_serial_gen::Entry::Kind::kField &&
		    !entry.field.skipped &&
		    std::ranges::find(current, entry.field.name) ==
		        current.end())
		{
			current.push_back(entry.field.name);
		}
	}
	std::vector<Entry>& entries = types_[type.QualifiedName()];
	std::vector<std::string> removed;
	for (const Entry& entry : entries)
	{
		if (!entry.retired && std::ranges::find(current,
		                                        entry.field) == current.end())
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
	if (!removed.empty() && !added.empty() && !accept_removal)
	{
		std::string message = "in '" + type.QualifiedName() + "', ";
		for (std::size_t k = 0; k < removed.size(); ++k)
		{
			message += (k > 0 ? ", '" : "'") + removed[k] + "'";
		}
		message += " disappeared and ";
		for (std::size_t k = 0; k < added.size(); ++k)
		{
			message += (k > 0 ? ", '" : "'") + added[k] + "'";
		}
		message +=
		    " appeared. Renaming loses the old data. If the members were "
		    "removed, run again with --accept-removal";
		diagnostics.Error(file, type.line, type.column, "AS0301", message);
		return;
	}
	int next = 1;
	for (const Entry& entry : entries)
	{
		next = std::max(next, entry.id + 1);
	}
	for (Entry& entry : entries)
	{
		if (std::ranges::find(removed, entry.field) !=
		    removed.end())
		{
			entry.retired = true;
		}
	}
	for (const std::string& name : added)
	{
		entries.push_back({.field = name, .id = next++, .retired = false});
	}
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
	for (const auto& [type, entries] : types_)
	{
		std::vector<Entry> sorted = entries;
		std::ranges::sort(sorted,
		                  [](const Entry& a, const Entry& b) { return a.id < b.id; });
		for (const auto& [field, id, retired] : sorted)
		{
			text += type + ' ' + field + ' ' + std::to_string(id) +
			        (retired ? " retired\n" : "\n");
		}
	}
	return text;
}

}  // namespace auto_serial_gen
