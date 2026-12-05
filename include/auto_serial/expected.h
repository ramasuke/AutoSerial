// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_EXPECTED_H_
#define AUTO_SERIAL_EXPECTED_H_

#include <version>

#include "auto_serial/error.h"

// C++23 の std::expected があればそれを使う。なければ同じ使い方の自作の型。
// AUTO_SERIAL_USE_OWN_EXPECTED を定義すると、C++23 でも自作の型を使う。
#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L && \
    !defined(AUTO_SERIAL_USE_OWN_EXPECTED)
#define AUTO_SERIAL_STD_EXPECTED 1
#include <expected>
#else
#define AUTO_SERIAL_STD_EXPECTED 0
#include <cstdlib>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>
#endif

namespace auto_serial
{

#if AUTO_SERIAL_STD_EXPECTED

// 自作の型を使う翻訳単位と混ざると、リンクエラーになるよう名前空間を分ける。
inline namespace v1_std
{

template <typename T>
using Expected = std::expected<T, Error>;
using Unexpected = std::unexpected<Error>;

}  // namespace v1_std

#else

inline namespace v1_own
{

class Unexpected
{
public:
	explicit Unexpected(Error error) : error_(std::move(error)) {}

	const Error& error() const& noexcept { return error_; }
	Error& error() & noexcept { return error_; }
	Error&& error() && noexcept { return std::move(error_); }

private:
	Error error_;
};

template <typename T>
class Expected;

namespace expected_detail
{

template <typename T>
inline constexpr bool kIsExpected = false;
template <typename T>
inline constexpr bool kIsExpected<Expected<T> > = true;

}  // namespace expected_detail

// std::expected<T, Error> と同じ使い方の部分だけを持つ。
// 例外を使わないので、値がないときの value() は std::abort() する。
template <typename T>
class [[nodiscard]] Expected
{
public:
	using value_type = T;
	using error_type = Error;

	Expected()
	    requires std::is_default_constructible_v<T>
	    : storage_(std::in_place_index<0>)
	{
	}

	template <typename U = T>
	    requires(std::is_constructible_v<T, U> &&
	             !std::is_same_v<std::remove_cvref_t<U>, Expected> &&
	             !std::is_same_v<std::remove_cvref_t<U>, Unexpected> &&
	             !std::is_same_v<std::remove_cvref_t<U>, std::in_place_t>)
	explicit(!std::is_convertible_v<U, T>) Expected(U&& value)
	    : storage_(std::in_place_index<0>, std::forward<U>(value))
	{
	}

	template <typename... Args>
	explicit Expected(std::in_place_t, Args&&... args)
	    : storage_(std::in_place_index<0>, std::forward<Args>(args)...)
	{
	}

	Expected(const Unexpected& unexpected)
	    : storage_(std::in_place_index<1>, unexpected.error())
	{
	}

	Expected(Unexpected&& unexpected)
	    : storage_(std::in_place_index<1>, std::move(unexpected).error())
	{
	}

	bool has_value() const noexcept { return storage_.index() == 0; }
	explicit operator bool() const noexcept { return has_value(); }

	T& operator*() & noexcept { return *std::get_if<0>(&storage_); }
	const T& operator*() const& noexcept { return *std::get_if<0>(&storage_); }
	T&& operator*() && noexcept
	{
		return std::move(*std::get_if<0>(&storage_));
	}
	T* operator->() noexcept { return std::get_if<0>(&storage_); }
	const T* operator->() const noexcept { return std::get_if<0>(&storage_); }

	T& value() & noexcept
	{
		AbortIfError();
		return **this;
	}
	const T& value() const& noexcept
	{
		AbortIfError();
		return **this;
	}
	T&& value() && noexcept
	{
		AbortIfError();
		return std::move(**this);
	}

	Error& error() & noexcept { return *std::get_if<1>(&storage_); }
	const Error& error() const& noexcept { return *std::get_if<1>(&storage_); }
	Error&& error() && noexcept
	{
		return std::move(*std::get_if<1>(&storage_));
	}

	template <typename U>
	T value_or(U&& fallback) const&
	{
		return has_value() ? **this : static_cast<T>(std::forward<U>(fallback));
	}

	template <typename U>
	T value_or(U&& fallback) &&
	{
		return has_value() ? std::move(**this)
		                   : static_cast<T>(std::forward<U>(fallback));
	}

	template <typename F>
	auto and_then(F&& f) const&
	{
		using Result = std::remove_cvref_t<std::invoke_result_t<F, const T&> >;
		static_assert(expected_detail::kIsExpected<Result>);
		if (has_value())
		{
			return std::invoke(std::forward<F>(f), **this);
		}
		return Result(Unexpected(error()));
	}

	template <typename F>
	auto and_then(F&& f) &&
	{
		using Result = std::remove_cvref_t<std::invoke_result_t<F, T&&> >;
		static_assert(expected_detail::kIsExpected<Result>);
		if (has_value())
		{
			return std::invoke(std::forward<F>(f), std::move(**this));
		}
		return Result(Unexpected(std::move(*this).error()));
	}

	template <typename F>
	auto transform(F&& f) const&
	{
		using U = std::remove_cv_t<std::invoke_result_t<F, const T&> >;
		if (!has_value())
		{
			return Expected<U>(Unexpected(error()));
		}
		if constexpr (std::is_void_v<U>)
		{
			std::invoke(std::forward<F>(f), **this);
			return Expected<U>();
		}
		else
		{
			return Expected<U>(std::invoke(std::forward<F>(f), **this));
		}
	}

private:
	void AbortIfError() const noexcept
	{
		if (!has_value())
		{
			std::abort();
		}
	}

	std::variant<T, Error> storage_;
};

template <>
class [[nodiscard]] Expected<void>
{
public:
	using value_type = void;
	using error_type = Error;

	Expected() noexcept = default;
	Expected(const Unexpected& unexpected) : error_(unexpected.error()) {}
	Expected(Unexpected&& unexpected) : error_(std::move(unexpected).error()) {}

	bool has_value() const noexcept { return !error_.has_value(); }
	explicit operator bool() const noexcept { return has_value(); }

	void operator*() const noexcept {}
	void value() const noexcept
	{
		if (!has_value())
		{
			std::abort();
		}
	}

	Error& error() & noexcept { return *error_; }
	const Error& error() const& noexcept { return *error_; }
	Error&& error() && noexcept { return std::move(*error_); }

	template <typename F>
	auto and_then(F&& f) const&
	{
		using Result = std::remove_cvref_t<std::invoke_result_t<F> >;
		static_assert(expected_detail::kIsExpected<Result>);
		if (has_value())
		{
			return std::invoke(std::forward<F>(f));
		}
		return Result(Unexpected(error()));
	}

private:
	std::optional<Error> error_;
};

}  // namespace v1_own

#endif

}  // namespace auto_serial

#endif  // AUTO_SERIAL_EXPECTED_H_
