#include "auto_serial_gen/hierarchy.h"

#include <string_view>
#include <utility>

namespace auto_serial_gen
{
namespace
{

struct Node
{
	const RecordType* type = nullptr;
	const std::filesystem::path* header = nullptr;
};

using Nodes = std::map<std::string, Node>;

// "Base<int, 2>" は "Base"。
std::string WithoutTemplateArguments(const std::string& base)
{
	std::string name;
	int depth = 0;
	for (const char c : BaseName(base))
	{
		if (c == '<')
		{
			++depth;
		}
		else if (c == '>')
		{
			--depth;
		}
		else if (depth == 0)
		{
			name += c;
		}
	}
	return name;
}

// base が指す、印を付けた型の名前。見つからなければ空。
std::string Resolve(const Nodes& nodes,
                    const RecordType& type,
                    const std::string& base)
{
	const std::string name = WithoutTemplateArguments(base);
	if (name.starts_with("::"))
	{
		const std::string global = name.substr(2);
		return nodes.contains(global) ? global : "";
	}
	// 型の名前から最後の区切りを 1 つずつ外したものが、外側の場所。
	std::string scope = type.QualifiedName();
	while (!scope.empty())
	{
		const std::size_t separator = scope.rfind("::");
		scope.resize(separator == std::string::npos ? 0 : separator);
		const std::string candidate =
		    scope.empty() ? name : scope + "::" + name;
		if (nodes.contains(candidate))
		{
			return candidate;
		}
	}
	return "";
}

}  // namespace

Hierarchy::Hierarchy(const std::vector<ParsedHeader>& headers)
{
	// #if で定義を分けた型は同じ名前で 2 つ以上あるので、全部の基底を見る。
	Nodes nodes;
	for (const ParsedHeader& header : headers)
	{
		for (const RecordType& type : header.types)
		{
			nodes.try_emplace(type.QualifiedName(),
			                  Node{.type = &type, .header = &header.path});
		}
	}
	std::map<std::string, std::set<std::string>> bases;
	for (const ParsedHeader& header : headers)
	{
		for (const RecordType& type : header.types)
		{
			const std::string name = type.QualifiedName();
			for (const std::string& base : type.bases)
			{
				const std::string resolved = Resolve(nodes, type, base);
				if (!resolved.empty() && resolved != name)
				{
					bases[name].insert(resolved);
				}
			}
			if (!type.is_template() &&
			    (!type.bases.empty() || type.declares_virtual))
			{
				numbered_.insert(name);
			}
		}
	}
	for (const auto& [name, node] : nodes)
	{
		if (node.type->is_template())
		{
			continue;
		}
		// 自分の基底をすべてたどり、それぞれに自分を足す。
		std::set<std::string> ancestors;
		std::vector<std::string> pending{name};
		while (!pending.empty())
		{
			const std::string current = std::move(pending.back());
			pending.pop_back();
			for (const std::string& base : bases[current])
			{
				if (base != name && ancestors.insert(base).second)
				{
					pending.push_back(base);
				}
			}
		}
		for (const std::string& ancestor : ancestors)
		{
			if (!nodes.at(ancestor).type->is_template())
			{
				derived_[ancestor].push_back(
				    {.name = name, .header = *node.header});
				numbered_.insert(ancestor);
			}
		}
	}
}

const std::vector<Hierarchy::DerivedType>& Hierarchy::DerivedOf(
    const std::string& type) const
{
	static const std::vector<DerivedType> kNone;
	const auto found = derived_.find(type);
	return found == derived_.end() ? kNone : found->second;
}

}  // namespace auto_serial_gen
