// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_INTERNAL_INITIALIZER_COUNT_H_
#define AUTO_SERIAL_INTERNAL_INITIALIZER_COUNT_H_

#include <cstddef>
#include <type_traits>

namespace auto_serial::internal
{

// 集成体の初期化子の数を数える。生成ツールが、拾ったメンバーの数と比べる
// static_assert を書き、読み落としをコンパイルエラーにする。
struct AnyInitializer
{
	template <typename T>
	constexpr operator T() const noexcept
	{
		return T{};
	}
};

template <typename T, typename... Args>
constexpr std::size_t CountInitializers() noexcept
{
	if constexpr (requires { T{Args{}..., AnyInitializer{}}; })
	{
		return CountInitializers<T, Args..., AnyInitializer>();
	}
	else
	{
		return sizeof...(Args);
	}
}

// 配列のメンバーは、要素の数だけ初期化子を取る。
template <typename Member>
inline constexpr std::size_t kInitializerSlots =
    std::is_array_v<Member>
        ? sizeof(Member) / sizeof(std::remove_all_extents_t<Member>)
        : 1;

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_INTERNAL_INITIALIZER_COUNT_H_
