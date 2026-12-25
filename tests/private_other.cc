#include "game.auto_serial.h"

namespace
{

struct DoubleInts
{
	template <typename B, typename Self>
	void Base(std::uint32_t, std::string_view, Self&)
	{
	}

	template <typename V>
	void Field(std::uint32_t, std::string_view, V& value)
	{
		if constexpr (std::is_same_v<V, int>)
		{
			value *= 2;
		}
	}

	void Done() {}
};

}  // namespace

game::Boss DoubleHpInOtherUnit(const game::Boss& boss)
{
	game::Boss copy = boss;
	auto_serial::Fields<game::Boss>::Visit(DoubleInts{}, copy);
	return copy;
}
