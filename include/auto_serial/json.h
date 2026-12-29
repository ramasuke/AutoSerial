// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_JSON_H_
#define AUTO_SERIAL_JSON_H_

// JSON。人が読む・直すデータ (設定やデバッグの出力) に使う。
//
// 型はオブジェクトで、基底クラスはその名前のキーの下のオブジェクトに入れる
// (派生クラスと同じ名前のメンバーがあっても重ならない)。
// 入れ物・配列・pair・tuple は配列、map は [キー, 値] の配列、optional は
// 空なら null、variant は {"index": 添字, "value": 値}。unique_ptr は空なら
// null で、仮想関数のある型を指すなら {"type": 型の名前, "value": 値}。
// 読むとき、知らないキーは飛ばし、ないキーのメンバーは初期値のままにする。

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <variant>
#include <vector>

#include "auto_serial/error.h"
#include "auto_serial/fields.h"
#include "auto_serial/internal/pointer.h"
#include "auto_serial/traits.h"

namespace auto_serial::internal
{

class JsonWriter;

class JsonRecordWriter
{
public:
	explicit JsonRecordWriter(JsonWriter& writer) noexcept : writer_(writer) {}

	template <typename B, typename Self>
	void Base(std::uint32_t, std::string_view name, const Self& self);

	template <typename V>
	void Field(std::uint32_t, std::string_view name, const V& value);

	void Done() {}

private:
	JsonWriter& writer_;
	bool first_ = true;
};

class JsonWriter
{
public:
	explicit JsonWriter(std::string& out) noexcept : out_(out) {}

	bool failed() const noexcept { return error_.has_value(); }
	std::optional<Error>& error() noexcept { return error_; }

	template <typename T>
	void Value(const T& value)
	{
		using U = std::remove_cv_t<T>;
		RequireSerializable<U>();
		if (failed())
		{
			return;
		}
		if constexpr (Wrapped<U>)
		{
			const InnerOf<U>& inner = Wrapper<U>::Get(value);
			Value(inner);
		}
		else if constexpr (Boolean<U>)
		{
			out_ += value ? "true" : "false";
		}
		else if constexpr (Integer<U> || Enum<U>)
		{
			using I = IntegerOf<U>;
			if constexpr (std::is_signed_v<I>)
			{
				Number(static_cast<std::int64_t>(static_cast<I>(value)));
			}
			else
			{
				Number(static_cast<std::uint64_t>(static_cast<I>(value)));
			}
		}
		else if constexpr (Float<U>)
		{
			if (!std::isfinite(value))
			{
				error_ =
				    Error{ErrorCode::kNotRepresentable, {}, "NaN or infinity"};
				return;
			}
			Number(value);
		}
		else if constexpr (String<U>)
		{
			Quote(value);
		}
		else if constexpr (Optional<U>)
		{
			if (value.has_value())
			{
				Value(*value);
			}
			else
			{
				out_ += "null";
			}
		}
		else if constexpr (UniquePtr<U>)
		{
			if (value != nullptr)
			{
				Pointee(*value);
			}
			else
			{
				out_ += "null";
			}
		}
		else if constexpr (Variant<U>)
		{
			out_ += "{\"index\":";
			Number(static_cast<std::uint64_t>(value.index()));
			out_ += ",\"value\":";
			std::visit([&](const auto& alternative) { Value(alternative); },
			           value);
			out_ += '}';
		}
		else if constexpr (FixedArray<U> || Container<U>)
		{
			out_ += '[';
			std::size_t index = 0;
			for (const auto& element : value)
			{
				if (index != 0)
				{
					out_ += ',';
				}
				Value(element);
				if (failed())
				{
					return PrependIndex(*error_, index);
				}
				++index;
			}
			out_ += ']';
		}
		else if constexpr (TupleLike<U>)
		{
			out_ += '[';
			std::apply(
			    [&](const auto&... elements)
			    {
				    bool first = true;
				    ((out_ += first ? "" : ",", first = false, Value(elements)),
				     ...);
			    },
			    value);
			out_ += ']';
		}
		else if constexpr (Record<U>)
		{
			out_ += '{';
			JsonRecordWriter record(*this);
			Fields<U>::Visit(record, value);
			out_ += '}';
		}
	}

	void Quote(std::string_view text)
	{
		static constexpr char kHex[] = "0123456789abcdef";
		out_ += '"';
		for (const char c : text)
		{
			switch (c)
			{
				case '"':
					out_ += "\\\"";
					break;
				case '\\':
					out_ += "\\\\";
					break;
				case '\n':
					out_ += "\\n";
					break;
				case '\r':
					out_ += "\\r";
					break;
				case '\t':
					out_ += "\\t";
					break;
				default:
					if (static_cast<unsigned char>(c) < 0x20)
					{
						const auto byte = static_cast<unsigned char>(c);
						out_ += "\\u00";
						out_ += kHex[byte >> 4];
						out_ += kHex[byte & 0xF];
					}
					else
					{
						out_ += c;
					}
			}
		}
		out_ += '"';
	}

	void Raw(char c) { out_ += c; }

private:
	// unique_ptr の指す先。
	template <typename E>
	void Pointee(const E& object)
	{
		if constexpr (IsPolymorphicTarget<E>())
		{
			const bool found =
			    WriteObject(object,
			                [this](std::uint32_t, std::string_view name,
			                       const auto& derived)
			                {
				                out_ += "{\"type\":";
				                Quote(name);
				                out_ += ",\"value\":";
				                Value(derived);
				                out_ += '}';
			                });
			if (!found)
			{
				error_ =
				    Error{ErrorCode::kUnknownType, {}, typeid(object).name()};
			}
		}
		else
		{
			Value(object);
		}
	}

	template <typename N>
	void Number(N value)
	{
		char buffer[64];
		const auto result =
		    std::to_chars(buffer, buffer + sizeof(buffer), value);
		out_.append(buffer, result.ptr);
	}

	std::string& out_;
	std::optional<Error> error_;
};

template <typename B, typename Self>
void JsonRecordWriter::Base(std::uint32_t,
                            std::string_view name,
                            const Self& self)
{
	static_assert(Record<B>,
	              "auto_serial: a base class must also be marked with "
	              "AUTO_SERIAL_CLASS.");
	Field(0, name, static_cast<const B&>(self));
}

template <typename V>
void JsonRecordWriter::Field(std::uint32_t,
                             std::string_view name,
                             const V& value)
{
	if (writer_.failed())
	{
		return;
	}
	if (!first_)
	{
		writer_.Raw(',');
	}
	first_ = false;
	writer_.Quote(name);
	writer_.Raw(':');
	writer_.Value(value);
	if (writer_.failed())
	{
		PrependField(*writer_.error(), name);
	}
}

// 読むときは、いったん木にしてから型に当てはめる。
struct JsonValue
{
	enum class Kind : std::uint8_t
	{
		kNull,
		kBool,
		kNumber,
		kString,
		kArray,
		kObject,
	};

	Kind kind = Kind::kNull;
	bool boolean = false;
	// 数ならその文字列 (整数を丸めずに読むため)、文字列ならその中身。
	std::string text;
	// 配列の要素、またはオブジェクトの値。
	std::vector<JsonValue> items;
	// オブジェクトのキー。items と同じ順。
	std::vector<std::string> keys;

	const JsonValue* Find(std::string_view key) const noexcept
	{
		for (std::size_t i = keys.size(); i > 0; --i)
		{
			if (keys[i - 1] == key)
			{
				return &items[i - 1];
			}
		}
		return nullptr;
	}
};

class JsonParser
{
public:
	explicit JsonParser(std::string_view text) noexcept : text_(text) {}

	std::optional<Error> Parse(JsonValue& root)
	{
		SkipSpace();
		if (!ParseValue(root, 0))
		{
			return error_;
		}
		SkipSpace();
		if (position_ != text_.size())
		{
			return Error{ErrorCode::kTrailingData, {}, At()};
		}
		return std::nullopt;
	}

private:
	static constexpr int kMaxDepth = 512;

	std::string At() const { return "at byte " + std::to_string(position_); }

	bool Fail(ErrorCode code = ErrorCode::kSyntax)
	{
		error_ = Error{code, {}, At()};
		return false;
	}

	void SkipSpace() noexcept
	{
		while (position_ < text_.size() &&
		       (text_[position_] == ' ' || text_[position_] == '\t' ||
		        text_[position_] == '\n' || text_[position_] == '\r'))
		{
			++position_;
		}
	}

	bool Consume(char c) noexcept
	{
		if (position_ < text_.size() && text_[position_] == c)
		{
			++position_;
			return true;
		}
		return false;
	}

	bool ConsumeWord(std::string_view word) noexcept
	{
		if (text_.substr(position_, word.size()) == word)
		{
			position_ += word.size();
			return true;
		}
		return false;
	}

	bool ParseValue(JsonValue& value, int depth)
	{
		if (depth > kMaxDepth)
		{
			return Fail(ErrorCode::kBadLength);
		}
		if (position_ >= text_.size())
		{
			return Fail(ErrorCode::kUnexpectedEnd);
		}
		const char c = text_[position_];
		if (c == '{')
		{
			return ParseObject(value, depth);
		}
		if (c == '[')
		{
			return ParseArray(value, depth);
		}
		if (c == '"')
		{
			value.kind = JsonValue::Kind::kString;
			return ParseString(value.text);
		}
		if (ConsumeWord("true") || ConsumeWord("false"))
		{
			value.kind = JsonValue::Kind::kBool;
			value.boolean = c == 't';
			return true;
		}
		if (ConsumeWord("null"))
		{
			value.kind = JsonValue::Kind::kNull;
			return true;
		}
		return ParseNumber(value);
	}

	bool ParseObject(JsonValue& value, int depth)
	{
		value.kind = JsonValue::Kind::kObject;
		++position_;
		SkipSpace();
		if (Consume('}'))
		{
			return true;
		}
		while (true)
		{
			SkipSpace();
			if (position_ >= text_.size() || text_[position_] != '"')
			{
				return Fail();
			}
			std::string key;
			if (!ParseString(key))
			{
				return false;
			}
			SkipSpace();
			if (!Consume(':'))
			{
				return Fail();
			}
			SkipSpace();
			JsonValue item;
			if (!ParseValue(item, depth + 1))
			{
				return false;
			}
			value.keys.push_back(std::move(key));
			value.items.push_back(std::move(item));
			SkipSpace();
			if (Consume('}'))
			{
				return true;
			}
			if (!Consume(','))
			{
				return Fail();
			}
		}
	}

	bool ParseArray(JsonValue& value, int depth)
	{
		value.kind = JsonValue::Kind::kArray;
		++position_;
		SkipSpace();
		if (Consume(']'))
		{
			return true;
		}
		while (true)
		{
			SkipSpace();
			JsonValue item;
			if (!ParseValue(item, depth + 1))
			{
				return false;
			}
			value.items.push_back(std::move(item));
			SkipSpace();
			if (Consume(']'))
			{
				return true;
			}
			if (!Consume(','))
			{
				return Fail();
			}
		}
	}

	bool ParseNumber(JsonValue& value)
	{
		const std::size_t start = position_;
		auto digits = [this]
		{
			const std::size_t before = position_;
			while (position_ < text_.size() && text_[position_] >= '0' &&
			       text_[position_] <= '9')
			{
				++position_;
			}
			return position_ - before;
		};
		Consume('-');
		const std::size_t integer_start = position_;
		const std::size_t integer_digits = digits();
		if (integer_digits == 0 ||
		    (integer_digits > 1 && text_[integer_start] == '0'))
		{
			position_ = start;
			return Fail();
		}
		if (Consume('.') && digits() == 0)
		{
			return Fail();
		}
		if (Consume('e') || Consume('E'))
		{
			if (!Consume('+'))
			{
				Consume('-');
			}
			if (digits() == 0)
			{
				return Fail();
			}
		}
		value.kind = JsonValue::Kind::kNumber;
		value.text.assign(text_.substr(start, position_ - start));
		return true;
	}

	bool ParseHex4(std::uint32_t& code) noexcept
	{
		if (text_.size() - position_ < 4)
		{
			return false;
		}
		code = 0;
		for (int i = 0; i < 4; ++i)
		{
			const char c = text_[position_++];
			code <<= 4;
			if (c >= '0' && c <= '9')
			{
				code |= static_cast<std::uint32_t>(c - '0');
			}
			else if (c >= 'a' && c <= 'f')
			{
				code |= static_cast<std::uint32_t>(c - 'a' + 10);
			}
			else if (c >= 'A' && c <= 'F')
			{
				code |= static_cast<std::uint32_t>(c - 'A' + 10);
			}
			else
			{
				return false;
			}
		}
		return true;
	}

	static void AppendUtf8(std::string& out, std::uint32_t code)
	{
		if (code < 0x80)
		{
			out += static_cast<char>(code);
		}
		else if (code < 0x800)
		{
			out += static_cast<char>(0xC0 | (code >> 6));
			out += static_cast<char>(0x80 | (code & 0x3F));
		}
		else if (code < 0x10000)
		{
			out += static_cast<char>(0xE0 | (code >> 12));
			out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (code & 0x3F));
		}
		else
		{
			out += static_cast<char>(0xF0 | (code >> 18));
			out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
			out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (code & 0x3F));
		}
	}

	bool ParseString(std::string& out)
	{
		++position_;
		while (true)
		{
			if (position_ >= text_.size())
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			const char c = text_[position_++];
			if (c == '"')
			{
				return true;
			}
			if (static_cast<unsigned char>(c) < 0x20)
			{
				return Fail();
			}
			if (c != '\\')
			{
				out += c;
				continue;
			}
			if (position_ >= text_.size())
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			switch (text_[position_++])
			{
				case '"':
					out += '"';
					break;
				case '\\':
					out += '\\';
					break;
				case '/':
					out += '/';
					break;
				case 'b':
					out += '\b';
					break;
				case 'f':
					out += '\f';
					break;
				case 'n':
					out += '\n';
					break;
				case 'r':
					out += '\r';
					break;
				case 't':
					out += '\t';
					break;
				case 'u':
				{
					std::uint32_t code;
					if (!ParseHex4(code))
					{
						return Fail();
					}
					if (code >= 0xD800 && code <= 0xDBFF)
					{
						std::uint32_t low;
						if (!ConsumeWord("\\u") || !ParseHex4(low) ||
						    low < 0xDC00 || low > 0xDFFF)
						{
							return Fail();
						}
						code =
						    0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
					}
					else if (code >= 0xDC00 && code <= 0xDFFF)
					{
						return Fail();
					}
					AppendUtf8(out, code);
					break;
				}
				default:
					return Fail();
			}
		}
	}

	std::string_view text_;
	std::size_t position_ = 0;
	std::optional<Error> error_;
};

class JsonBinder;

class JsonRecordBinder
{
public:
	JsonRecordBinder(JsonBinder& binder, const JsonValue& object) noexcept
	    : binder_(binder), object_(object)
	{
	}

	template <typename B, typename Self>
	void Base(std::uint32_t, std::string_view name, Self& self);

	template <typename V>
	void Field(std::uint32_t, std::string_view name, V& value);

	void Done() {}

private:
	JsonBinder& binder_;
	const JsonValue& object_;
};

class JsonBinder
{
public:
	bool failed() const noexcept { return error_.has_value(); }
	std::optional<Error>& error() noexcept { return error_; }

	void Fail(ErrorCode code, std::string detail = {})
	{
		if (!failed())
		{
			error_ = Error{code, {}, std::move(detail)};
		}
	}

	template <typename T>
	void Value(const JsonValue& json, T& value)
	{
		using U = std::remove_cv_t<T>;
		using Kind = JsonValue::Kind;
		RequireSerializable<U>();
		if (failed())
		{
			return;
		}
		if constexpr (Wrapped<U>)
		{
			// 今の値を写して読む。失敗したら value は元のまま。
			InnerOf<U> inner = Wrapper<U>::Get(value);
			Value(json, inner);
			if (!failed())
			{
				value = Wrapper<U>::From(std::move(inner));
			}
		}
		else if constexpr (Boolean<U>)
		{
			if (json.kind != Kind::kBool)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			value = json.boolean;
		}
		else if constexpr (Integer<U> || Enum<U>)
		{
			using I = IntegerOf<U>;
			using Wide = std::conditional_t<std::is_signed_v<I>, std::int64_t,
			                                std::uint64_t>;
			if (json.kind != Kind::kNumber)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			Wide wide;
			const char* end = json.text.data() + json.text.size();
			const auto result = std::from_chars(json.text.data(), end, wide);
			if (result.ec != std::errc{} || result.ptr != end ||
			    wide < std::numeric_limits<I>::min() ||
			    wide > std::numeric_limits<I>::max())
			{
				return Fail(ErrorCode::kBadValue);
			}
			value = static_cast<U>(static_cast<I>(wide));
		}
		else if constexpr (Float<U>)
		{
			if (json.kind != Kind::kNumber)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			const char* end = json.text.data() + json.text.size();
			const auto result = std::from_chars(json.text.data(), end, value);
			if (result.ec != std::errc{} || result.ptr != end)
			{
				return Fail(ErrorCode::kBadValue);
			}
		}
		else if constexpr (String<U>)
		{
			if (json.kind != Kind::kString)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			value = json.text;
		}
		else if constexpr (Optional<U>)
		{
			if (json.kind == Kind::kNull)
			{
				value.reset();
				return;
			}
			Value(json, value.emplace(Make<typename U::value_type>()));
		}
		else if constexpr (UniquePtr<U>)
		{
			using E = typename U::element_type;
			if (json.kind == Kind::kNull)
			{
				value.reset();
				return;
			}
			if constexpr (IsPolymorphicTarget<E>())
			{
				const JsonValue* type_json =
				    json.kind == Kind::kObject ? json.Find("type") : nullptr;
				const JsonValue* value_json =
				    json.kind == Kind::kObject ? json.Find("value") : nullptr;
				if (type_json == nullptr || value_json == nullptr ||
				    type_json->kind != Kind::kString)
				{
					return Fail(ErrorCode::kTypeMismatch);
				}
				const bool found = ReadObject(
				    value,
				    [&](std::uint32_t, std::string_view name)
				    { return name == type_json->text; },
				    [&](auto& derived) { Value(*value_json, derived); });
				if (!found)
				{
					Fail(ErrorCode::kUnknownType, std::string(type_json->text));
				}
			}
			else
			{
				value.reset(new E(Make<E>()));
				Value(json, *value);
			}
		}
		else if constexpr (Variant<U>)
		{
			const JsonValue* index_json =
			    json.kind == Kind::kObject ? json.Find("index") : nullptr;
			const JsonValue* value_json =
			    json.kind == Kind::kObject ? json.Find("value") : nullptr;
			if (index_json == nullptr || value_json == nullptr)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			std::size_t index = 0;
			Value(*index_json, index);
			if (failed())
			{
				return;
			}
			if (index >= std::variant_size_v<U>)
			{
				return Fail(ErrorCode::kBadValue);
			}
			[&]<std::size_t... I>(std::index_sequence<I...>)
			{
				static_cast<void>(
				    ((index == I
				          ? (Value(
				                 *value_json,
				                 value.template emplace<I>(
				                     Make<std::variant_alternative_t<I, U>>())),
				             true)
				          : false) ||
				     ...));
			}(std::make_index_sequence<std::variant_size_v<U>>());
		}
		else if constexpr (FixedArray<U>)
		{
			if (json.kind != Kind::kArray)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			if (json.items.size() > kArraySize<U>)
			{
				return Fail(ErrorCode::kBadLength);
			}
			std::size_t index = 0;
			for (auto& element : value)
			{
				if (index == json.items.size())
				{
					break;
				}
				Value(json.items[index], element);
				if (failed())
				{
					return PrependIndex(*error_, index);
				}
				++index;
			}
		}
		else if constexpr (TupleLike<U>)
		{
			if (json.kind != Kind::kArray)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			if (json.items.size() != std::tuple_size_v<U>)
			{
				return Fail(ErrorCode::kBadLength);
			}
			std::size_t index = 0;
			std::apply([&](auto&... elements)
			           { ((Value(json.items[index++], elements)), ...); },
			           value);
		}
		else if constexpr (Container<U>)
		{
			if (json.kind != Kind::kArray)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			value.clear();
			for (std::size_t index = 0; index < json.items.size(); ++index)
			{
				auto element = Make<ContainerElement<U>>();
				Value(json.items[index], element);
				if (failed())
				{
					return PrependIndex(*error_, index);
				}
				value.insert(value.end(), std::move(element));
			}
		}
		else if constexpr (Record<U>)
		{
			if (json.kind != Kind::kObject)
			{
				return Fail(ErrorCode::kTypeMismatch);
			}
			JsonRecordBinder record(*this, json);
			Fields<U>::Visit(record, value);
		}
	}

private:
	std::optional<Error> error_;
};

// キーがなければ基底クラスは元の値のまま。あれば、その下のオブジェクトを
// 基底クラスの型として読む。
template <typename B, typename Self>
void JsonRecordBinder::Base(std::uint32_t, std::string_view name, Self& self)
{
	static_assert(Record<B>,
	              "auto_serial: a base class must also be marked with "
	              "AUTO_SERIAL_CLASS.");
	Field(0, name, static_cast<B&>(self));
}

template <typename V>
void JsonRecordBinder::Field(std::uint32_t, std::string_view name, V& value)
{
	if (binder_.failed())
	{
		return;
	}
	const JsonValue* json = object_.Find(name);
	if (json == nullptr)
	{
		return;
	}
	binder_.Value(*json, value);
	if (binder_.failed())
	{
		PrependField(*binder_.error(), name);
	}
}

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_JSON_H_
