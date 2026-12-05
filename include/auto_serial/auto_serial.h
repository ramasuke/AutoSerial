// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_AUTO_SERIAL_H_
#define AUTO_SERIAL_AUTO_SERIAL_H_

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "auto_serial/error.h"
#include "auto_serial/evolving.h"
#include "auto_serial/expected.h"
#include "auto_serial/fields.h"
#include "auto_serial/fixed.h"
#include "auto_serial/internal/initializer_count.h"
#include "auto_serial/internal/private_access.h"
#include "auto_serial/json.h"
#include "auto_serial/marker.h"
#include "auto_serial/traits.h"
#include "auto_serial/version.h"

namespace auto_serial
{

// 値だけを詰める。型の定義が同じものどうしでだけ読める。
struct Fixed
{
};

// メンバーごとに番号を付ける。メンバーを足し引きしても読める。
struct Evolving
{
};

template <typename Format = Evolving, typename T>
Expected<std::vector<std::byte>> Write(const T& value)
{
	std::vector<std::byte> bytes;
	if constexpr (std::is_same_v<Format, Fixed>)
	{
		internal::ByteOutput(bytes).PutLittle(internal::ShapeOf<T>());
		internal::FixedWriter writer(bytes);
		writer.Value(value);
	}
	else
	{
		static_assert(std::is_same_v<Format, Evolving>,
		              "auto_serial: Format must be Fixed or Evolving.");
		internal::EvolvingWriter writer(bytes);
		writer.Value(value);
	}
	return bytes;
}

// value に読み込む。失敗したとき、value は途中まで書き換わっている。
template <typename Format = Evolving, typename T>
Expected<void> ReadInto(std::span<const std::byte> bytes, T& value)
{
	std::optional<Error> error;
	if constexpr (std::is_same_v<Format, Fixed>)
	{
		internal::FixedReader reader(bytes);
		std::uint64_t shape = 0;
		if (!reader.input().GetLittle(shape))
		{
			return Unexpected(Error{ErrorCode::kUnexpectedEnd, {}, {}});
		}
		if (shape != internal::ShapeOf<T>())
		{
			return Unexpected(Error{ErrorCode::kShapeMismatch, {}, {}});
		}
		reader.Value(value);
		if (!reader.failed() && !reader.input().AtEnd())
		{
			reader.Fail(ErrorCode::kTrailingData);
		}
		error = reader.error();
	}
	else
	{
		static_assert(std::is_same_v<Format, Evolving>,
		              "auto_serial: Format must be Fixed or Evolving.");
		internal::EvolvingReader reader(bytes);
		reader.Value(value);
		if (!reader.failed() && !reader.AtEnd())
		{
			reader.Fail(ErrorCode::kTrailingData);
		}
		error = std::move(reader.error());
	}
	if (error.has_value())
	{
		return Unexpected(std::move(*error));
	}
	return {};
}

template <typename T, typename Format = Evolving>
Expected<T> Read(std::span<const std::byte> bytes)
{
	static_assert(std::is_default_constructible_v<T>,
	              "auto_serial: Read<T> needs a default constructor. Use "
	              "ReadInto for other types.");
	T value{};
	auto result = ReadInto<Format>(bytes, value);
	if (!result.has_value())
	{
		return Unexpected(std::move(result).error());
	}
	return value;
}

template <typename T>
Expected<std::string> ToJson(const T& value)
{
	std::string text;
	internal::JsonWriter writer(text);
	writer.Value(value);
	if (writer.failed())
	{
		return Unexpected(std::move(*writer.error()));
	}
	return text;
}

// value に読み込む。JSON にないメンバーは、元の値のまま。
template <typename T>
Expected<void> FromJsonInto(std::string_view text, T& value)
{
	internal::JsonValue root;
	if (auto error = internal::JsonParser(text).Parse(root); error.has_value())
	{
		return Unexpected(std::move(*error));
	}
	internal::JsonBinder binder;
	binder.Value(root, value);
	if (binder.failed())
	{
		return Unexpected(std::move(*binder.error()));
	}
	return {};
}

template <typename T>
Expected<T> FromJson(std::string_view text)
{
	static_assert(std::is_default_constructible_v<T>,
	              "auto_serial: FromJson<T> needs a default constructor. Use "
	              "FromJsonInto for other types.");
	T value{};
	auto result = FromJsonInto(text, value);
	if (!result.has_value())
	{
		return Unexpected(std::move(result).error());
	}
	return value;
}

}  // namespace auto_serial

#endif  // AUTO_SERIAL_AUTO_SERIAL_H_
