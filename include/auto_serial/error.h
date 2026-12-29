// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_ERROR_H_
#define AUTO_SERIAL_ERROR_H_

#include <cstddef>
#include <string>
#include <string_view>

namespace auto_serial
{

enum class ErrorCode
{
	// データが途中で終わっている。
	kUnexpectedEnd,
	// 読み終わったあとにデータが残っている。
	kTrailingData,
	// 固定の形式で、書いたときと型の形が違う。
	kShapeMismatch,
	// 進化の形式や JSON で、データの種類がメンバーの型と合わない。
	kTypeMismatch,
	// 長さや要素の数がおかしい。
	kBadLength,
	// 値がメンバーの型に入らない (範囲の外、bool が 0 と 1 以外など)。
	kBadValue,
	// std::unique_ptr の指す先の型が、派生クラスの一覧にない。
	kUnknownType,
	// JSON の書き方が正しくない。
	kSyntax,
	// その形式では表せない値 (JSON の NaN など)。
	kNotRepresentable,
};

struct Error
{
	ErrorCode code;
	// どこで起きたか。"shots_[2].speed" の形。いちばん外の値なら空。
	std::string path;
	// 補足 (JSON の何バイト目か、知らない型の番号や名前など)。なければ空。
	std::string detail;
};

constexpr std::string_view Describe(ErrorCode code) noexcept
{
	switch (code)
	{
		case ErrorCode::kUnexpectedEnd:
			return "unexpected end of data";
		case ErrorCode::kTrailingData:
			return "trailing data";
		case ErrorCode::kShapeMismatch:
			return "type shape mismatch";
		case ErrorCode::kTypeMismatch:
			return "type mismatch";
		case ErrorCode::kBadLength:
			return "bad length";
		case ErrorCode::kBadValue:
			return "bad value";
		case ErrorCode::kUnknownType:
			return "unknown type";
		case ErrorCode::kSyntax:
			return "syntax error";
		case ErrorCode::kNotRepresentable:
			return "value not representable";
	}
	return "unknown error";
}

// "shots_[2].speed: type mismatch (...)" の形。
inline std::string ToString(const Error& error)
{
	std::string text = error.path;
	if (!text.empty())
	{
		text += ": ";
	}
	text += Describe(error.code);
	if (!error.detail.empty())
	{
		text += " (";
		text += error.detail;
		text += ')';
	}
	return text;
}

namespace internal
{

inline void PrependField(Error& error, std::string_view name)
{
	if (error.path.empty() || error.path.front() == '[')
	{
		error.path.insert(0, name);
	}
	else
	{
		error.path.insert(0, 1, '.');
		error.path.insert(0, name);
	}
}

inline void PrependIndex(Error& error, std::size_t index)
{
	std::string segment = '[' + std::to_string(index) + ']';
	if (!error.path.empty() && error.path.front() != '[')
	{
		segment += '.';
	}
	error.path.insert(0, segment);
}

}  // namespace internal

}  // namespace auto_serial

#endif  // AUTO_SERIAL_ERROR_H_
