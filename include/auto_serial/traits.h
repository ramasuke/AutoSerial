// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_TRAITS_H_
#define AUTO_SERIAL_TRAITS_H_

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "auto_serial/fields.h"
#include "auto_serial/wrapper.h"

namespace auto_serial::internal
{

template <typename>
inline constexpr bool kAlwaysFalse = false;

template <typename T, template <typename...> class Template>
inline constexpr bool kIsSpecialization = false;
template <template <typename...> class Template, typename... Args>
inline constexpr bool kIsSpecialization<Template<Args...>, Template> = true;

template <typename T>
inline constexpr bool kIsStdArray = false;
template <typename T, std::size_t N>
inline constexpr bool kIsStdArray<std::array<T, N>> = true;

template <typename T>
concept Boolean = std::is_same_v<T, bool>;

template <typename T>
concept Integer = std::is_integral_v<T> && !std::is_same_v<T, bool>;

template <typename T>
concept Enum = std::is_enum_v<T>;

template <typename T>
concept Float = std::is_same_v<T, float> || std::is_same_v<T, double>;

template <typename T>
concept String = std::is_same_v<T, std::string>;

template <typename T>
concept Optional = kIsSpecialization<T, std::optional>;

template <typename T>
concept Variant = kIsSpecialization<T, std::variant>;

template <typename T>
inline constexpr bool kIsUniquePtr = false;
template <typename T>
inline constexpr bool kIsUniquePtr<std::unique_ptr<T>> =
    !std::is_array_v<T> && !std::is_const_v<T>;

// 既定の削除子で、1 つの値を指すもの。
template <typename T>
concept UniquePtr = kIsUniquePtr<T>;

// 要素の数が型で決まる列 (std::array と C の配列)。
template <typename T>
concept FixedArray = kIsStdArray<T> || std::is_bounded_array_v<T>;

template <typename T>
concept TupleLike =
    kIsSpecialization<T, std::pair> || kIsSpecialization<T, std::tuple>;

// 末尾に足していける入れ物 (vector・deque・list・set・map など)。
template <typename T>
concept Container = !String<T> && requires(T& c, typename T::value_type& v) {
	c.begin();
	c.end();
	c.size();
	c.clear();
	c.insert(c.end(), v);
};

template <typename T>
struct ElementOfImpl
{
	using Type = std::remove_cv_t<std::remove_all_extents_t<T>>;
};

template <typename T, std::size_t N>
struct ElementOfImpl<std::array<T, N>>
{
	using Type = T;
};

template <typename T, std::size_t N>
struct ElementOfImpl<T[N]>
{
	using Type = T;
};

template <typename T>
using ArrayElement = typename ElementOfImpl<T>::Type;

template <typename T>
inline constexpr std::size_t kArraySize = std::extent_v<T>;
template <typename T, std::size_t N>
inline constexpr std::size_t kArraySize<std::array<T, N>> = N;

// 読むときに 1 つずつ作る要素の型。map の要素は pair<const K, V> なので
// const を外した pair にする。
template <typename T>
struct ContainerElementImpl
{
	using Type = typename T::value_type;
};

template <typename T>
    requires requires {
	    typename T::key_type;
	    typename T::mapped_type;
    }
struct ContainerElementImpl<T>
{
	using Type = std::pair<typename T::key_type, typename T::mapped_type>;
};

template <typename T>
using ContainerElement = typename ContainerElementImpl<T>::Type;

// enum はその下の整数として書く。
template <typename T>
struct IntegerOfImpl
{
	using Type = T;
};

template <typename T>
    requires std::is_enum_v<T>
struct IntegerOfImpl<T>
{
	using Type = std::underlying_type_t<T>;
};

template <typename T>
using IntegerOf = typename IntegerOfImpl<T>::Type;

template <typename T>
using UnsignedOf = std::make_unsigned_t<IntegerOf<T>>;

// Wrapper を特殊化した型が、中の値として読み書きする型。
template <typename T>
using InnerOf = typename Wrapper<std::remove_cv_t<T>>::Inner;

// 型が直列化できない理由を、コンパイルエラーの文に出す。
template <typename T>
inline constexpr bool kSerializable =
    Boolean<T> || Integer<T> || Enum<T> || Float<T> || String<T> ||
    Optional<T> || UniquePtr<T> || Variant<T> || FixedArray<T> || TupleLike<T> ||
    Container<T> || Record<T> || Wrapped<T>;

template <typename T>
constexpr void RequireSerializable()
{
	static_assert(
	    kSerializable<T>,
	    "auto_serial: this type cannot be serialized. Mark the class "
	    "with AUTO_SERIAL_CLASS and include its .auto_serial.h, use a "
	    "supported standard type, or specialize auto_serial::Wrapper for "
	    "a type that wraps one value.");
	static_assert(
	    !(Wrapped<T> && Record<T>),
	    "auto_serial: this type has both AUTO_SERIAL_CLASS and a "
	    "specialization of auto_serial::Wrapper. Keep only one of them.");
}

// 読み込む先の値を作る。印を付けた型は Access のコンストラクタで、包む型は
// Wrapper の From で、pair・tuple・std::array は要素ごとに、ほかは
// 値初期化で作る。
template <typename T>
constexpr T Make();

template <typename T>
struct Maker
{
	static constexpr T Make() { return T{}; }
};

template <Record T>
struct Maker<T>
{
	static constexpr T Make() { return Constructor::Make<T>(); }
};

// 包む型は、中の値を作ってから包む。
template <typename T>
    requires Wrapped<T> && (!Record<T>)
struct Maker<T>
{
	static constexpr T Make()
	{
		return Wrapper<T>::From(internal::Make<InnerOf<T>>());
	}
};

template <typename A, typename B>
struct Maker<std::pair<A, B>>
{
	static constexpr std::pair<A, B> Make()
	{
		return std::pair<A, B>(internal::Make<A>(), internal::Make<B>());
	}
};

template <typename... Ts>
struct Maker<std::tuple<Ts...>>
{
	static constexpr std::tuple<Ts...> Make()
	{
		return std::tuple<Ts...>(internal::Make<Ts>()...);
	}
};

template <typename T, std::size_t N>
struct Maker<std::array<T, N>>
{
	static constexpr std::array<T, N> Make()
	{
		return []<std::size_t... I>(std::index_sequence<I...>) {
			return std::array<T, N>{
			    (static_cast<void>(I), internal::Make<T>())...};
		}(std::make_index_sequence<N>());
	}
};

template <typename T>
constexpr T Make()
{
	return Maker<T>::Make();
}

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_TRAITS_H_
