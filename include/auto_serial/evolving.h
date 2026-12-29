// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_EVOLVING_H_
#define AUTO_SERIAL_EVOLVING_H_

// 進化の形式。メンバーを足したり消したりしても、古いデータと新しいデータを
// 互いに読める。セーブデータなど、長く残るデータに使う。
//
// 値の書き方は 4 種類。
//   varint   bool・整数・enum (符号付きは ZigZag)
//   fixed32  float
//   fixed64  double
//   bytes    長さ (varint) のあとに中身。それ以外の全部
// bytes の中身は、文字列はそのまま、入れ物・配列・pair・tuple は要素の値を
// 並べたもの、optional と unique_ptr は空なら何もなし、variant は添字
// (varint) と値。仮想関数のある型を指す unique_ptr は、型の番号 (varint) と値。
// 型は「番号と種類 (varint で (番号 << 2) | 種類)」と値の組を並べたもの。
// 基底クラスにもメンバーと同じ並びの番号が付く。
//
// 読むとき、知らない番号は種類から長さが分かるので飛ばし、データにない
// 番号のメンバーは初期値のままにする。

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <variant>
#include <vector>

#include "auto_serial/error.h"
#include "auto_serial/fields.h"
#include "auto_serial/internal/bytes.h"
#include "auto_serial/internal/pointer.h"
#include "auto_serial/traits.h"

namespace auto_serial::internal
{

enum class WireType : std::uint8_t
{
	kVarint = 0,
	kFixed32 = 1,
	kFixed64 = 2,
	kBytes = 3,
};

template <typename T>
constexpr WireType WireTypeOf() noexcept
{
	using U = std::remove_cv_t<T>;
	if constexpr (Wrapped<U>)
	{
		return WireTypeOf<InnerOf<U>>();
	}
	else if constexpr (Boolean<U> || Integer<U> || Enum<U>)
	{
		return WireType::kVarint;
	}
	else if constexpr (std::is_same_v<U, float>)
	{
		return WireType::kFixed32;
	}
	else if constexpr (std::is_same_v<U, double>)
	{
		return WireType::kFixed64;
	}
	else
	{
		return WireType::kBytes;
	}
}

class EvolvingWriter;

class EvolvingRecordWriter
{
public:
	explicit EvolvingRecordWriter(EvolvingWriter& writer) noexcept
	    : writer_(writer)
	{
	}

	template <typename B, typename Self>
	void Base(std::uint32_t id, std::string_view, const Self& self);

	template <typename V>
	void Field(std::uint32_t id, std::string_view name, const V& value);

	void Done() {}

private:
	EvolvingWriter& writer_;
};

class EvolvingWriter
{
public:
	explicit EvolvingWriter(std::vector<std::byte>& bytes) noexcept
	    : out_(bytes)
	{
	}

	bool failed() const noexcept { return error_.has_value(); }
	std::optional<Error>& error() noexcept { return error_; }

	void Key(std::uint32_t id, WireType wire_type)
	{
		out_.PutVarint((static_cast<std::uint64_t>(id) << 2) |
		               static_cast<std::uint64_t>(wire_type));
	}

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
			out_.PutVarint(value ? 1 : 0);
		}
		else if constexpr (Integer<U> || Enum<U>)
		{
			using I = IntegerOf<U>;
			const I integer = static_cast<I>(value);
			if constexpr (std::is_signed_v<I>)
			{
				out_.PutVarint(ZigZag(integer));
			}
			else
			{
				out_.PutVarint(integer);
			}
		}
		else if constexpr (std::is_same_v<U, float>)
		{
			out_.PutLittle(std::bit_cast<std::uint32_t>(value));
		}
		else if constexpr (std::is_same_v<U, double>)
		{
			out_.PutLittle(std::bit_cast<std::uint64_t>(value));
		}
		else
		{
			const std::size_t start = out_.BeginLength();
			Payload(value);
			out_.EndLength(start);
		}
	}

private:
	template <typename U>
	void Payload(const U& value)
	{
		if constexpr (String<U>)
		{
			out_.PutRaw(value.data(), value.size());
		}
		else if constexpr (Optional<U>)
		{
			if (value.has_value())
			{
				Value(*value);
			}
		}
		else if constexpr (UniquePtr<U>)
		{
			if (value != nullptr)
			{
				Pointee(*value);
			}
		}
		else if constexpr (Variant<U>)
		{
			out_.PutVarint(value.index());
			std::visit([&](const auto& alternative) { Value(alternative); },
			           value);
		}
		else if constexpr (FixedArray<U> || Container<U>)
		{
			std::size_t index = 0;
			for (const auto& element : value)
			{
				Value(element);
				if (failed())
				{
					return PrependIndex(*error_, index);
				}
				++index;
			}
		}
		else if constexpr (TupleLike<U>)
		{
			std::apply([&](const auto&... elements) { (Value(elements), ...); },
			           value);
		}
		else if constexpr (Record<U>)
		{
			EvolvingRecordWriter record(*this);
			Fields<U>::Visit(record, value);
		}
	}

	// unique_ptr の指す先。
	template <typename E>
	void Pointee(const E& object)
	{
		if constexpr (IsPolymorphicTarget<E>())
		{
			const bool found = WriteObject(
			    object,
			    [this](std::uint32_t id, std::string_view, const auto& derived)
			    {
				    out_.PutVarint(id);
				    Value(derived);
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

	ByteOutput out_;
	std::optional<Error> error_;
};

template <typename B, typename Self>
void EvolvingRecordWriter::Base(std::uint32_t id,
                                std::string_view,
                                const Self& self)
{
	writer_.Key(id, WireType::kBytes);
	writer_.Value(static_cast<const B&>(self));
}

template <typename V>
void EvolvingRecordWriter::Field(std::uint32_t id,
                                 std::string_view name,
                                 const V& value)
{
	if (writer_.failed())
	{
		return;
	}
	writer_.Key(id, WireTypeOf<V>());
	writer_.Value(value);
	if (writer_.failed())
	{
		PrependField(*writer_.error(), name);
	}
}

class EvolvingReader
{
public:
	explicit EvolvingReader(std::span<const std::byte> bytes) noexcept
	    : in_(bytes)
	{
	}

	bool failed() const noexcept { return error_.has_value(); }
	std::optional<Error>& error() noexcept { return error_; }
	bool AtEnd() const noexcept { return in_.AtEnd(); }

	void Fail(ErrorCode code, std::string detail = {})
	{
		if (!failed())
		{
			error_ = Error{code, {}, std::move(detail)};
		}
	}

	// 値を 1 つ読む。
	template <typename T>
	void Value(T& value)
	{
		using U = std::remove_cv_t<T>;
		RequireSerializable<U>();
		if (failed())
		{
			return;
		}
		if constexpr (Wrapped<U>)
		{
			// 今の値を写して読む。失敗したら value は元のまま。
			InnerOf<U> inner = Wrapper<U>::Get(value);
			Value(inner);
			if (!failed())
			{
				value = Wrapper<U>::From(std::move(inner));
			}
		}
		else if constexpr (Boolean<U>)
		{
			std::uint64_t raw;
			if (!GetVarint(raw))
			{
				return;
			}
			if (raw > 1)
			{
				return Fail(ErrorCode::kBadValue);
			}
			value = raw == 1;
		}
		else if constexpr (Integer<U> || Enum<U>)
		{
			using I = IntegerOf<U>;
			std::uint64_t raw;
			if (!GetVarint(raw))
			{
				return;
			}
			if constexpr (std::is_signed_v<I>)
			{
				const std::int64_t integer = UnZigZag(raw);
				if (integer < std::numeric_limits<I>::min() ||
				    integer > std::numeric_limits<I>::max())
				{
					return Fail(ErrorCode::kBadValue);
				}
				value = static_cast<U>(static_cast<I>(integer));
			}
			else
			{
				if (raw > std::numeric_limits<I>::max())
				{
					return Fail(ErrorCode::kBadValue);
				}
				value = static_cast<U>(static_cast<I>(raw));
			}
		}
		else if constexpr (std::is_same_v<U, float>)
		{
			std::uint32_t bits;
			if (!in_.GetLittle(bits))
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			value = std::bit_cast<float>(bits);
		}
		else if constexpr (std::is_same_v<U, double>)
		{
			std::uint64_t bits;
			if (!in_.GetLittle(bits))
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			value = std::bit_cast<double>(bits);
		}
		else
		{
			std::span<const std::byte> payload;
			if (!GetBytes(payload))
			{
				return;
			}
			EvolvingReader inner(payload);
			inner.Payload(value);
			if (!inner.failed() && !inner.AtEnd())
			{
				inner.Fail(ErrorCode::kTrailingData);
			}
			error_ = std::move(inner.error_);
		}
	}

	// 1 つの値を、その種類のぶんだけ読み飛ばし、読んだバイトを返す。
	bool Skip(WireType wire_type, std::span<const std::byte>& encoded)
	{
		const std::size_t start = in_.position();
		bool ok = false;
		std::span<const std::byte> unused;
		switch (wire_type)
		{
			case WireType::kVarint:
			{
				std::uint64_t raw;
				ok = GetVarint(raw);
				break;
			}
			case WireType::kFixed32:
				ok = in_.GetRaw(4, unused);
				break;
			case WireType::kFixed64:
				ok = in_.GetRaw(8, unused);
				break;
			case WireType::kBytes:
				ok = GetBytes(unused);
				break;
		}
		if (!ok)
		{
			Fail(ErrorCode::kUnexpectedEnd);
			return false;
		}
		encoded = in_.Since(start);
		return true;
	}

private:
	friend class EvolvingRecordReader;

	struct Entry
	{
		std::uint32_t id;
		WireType wire_type;
		std::span<const std::byte> encoded;
	};

	bool GetVarint(std::uint64_t& raw)
	{
		if (!in_.GetVarint(raw))
		{
			Fail(ErrorCode::kUnexpectedEnd);
			return false;
		}
		return true;
	}

	bool GetBytes(std::span<const std::byte>& payload)
	{
		std::uint64_t length;
		if (!GetVarint(length))
		{
			return false;
		}
		if (length > in_.remaining())
		{
			Fail(ErrorCode::kBadLength);
			return false;
		}
		in_.GetRaw(static_cast<std::size_t>(length), payload);
		return true;
	}

	// bytes の中身を、終わりまで読む。
	template <typename U>
	void Payload(U& value);

	ByteInput in_;
	std::optional<Error> error_;
};

class EvolvingRecordReader
{
public:
	EvolvingRecordReader(
	    EvolvingReader& reader,
	    const std::vector<EvolvingReader::Entry>& entries) noexcept
	    : reader_(reader), entries_(entries)
	{
	}

	template <typename B, typename Self>
	void Base(std::uint32_t id, std::string_view, Self& self)
	{
		if (const EvolvingReader::Entry* found = Find(id))
		{
			Decode(*found, static_cast<B&>(self));
		}
	}

	template <typename V>
	void Field(std::uint32_t id, std::string_view name, V& value)
	{
		if (reader_.failed())
		{
			return;
		}
		const EvolvingReader::Entry* found = Find(id);
		if (found == nullptr)
		{
			return;
		}
		Decode(*found, value);
		if (reader_.failed())
		{
			PrependField(*reader_.error_, name);
		}
	}

	void Done() {}

private:
	// 同じ番号が 2 つあれば、あとのものを使う。
	const EvolvingReader::Entry* Find(std::uint32_t id) const
	{
		const EvolvingReader::Entry* found = nullptr;
		for (const auto& entry : entries_)
		{
			if (entry.id == id)
			{
				found = &entry;
			}
		}
		return found;
	}

	template <typename V>
	void Decode(const EvolvingReader::Entry& entry, V& value)
	{
		if (reader_.failed())
		{
			return;
		}
		if (entry.wire_type != WireTypeOf<V>())
		{
			return reader_.Fail(ErrorCode::kTypeMismatch);
		}
		EvolvingReader inner(entry.encoded);
		inner.Value(value);
		reader_.error_ = std::move(inner.error_);
	}

	EvolvingReader& reader_;
	const std::vector<EvolvingReader::Entry>& entries_;
};

template <typename U>
void EvolvingReader::Payload(U& value)
{
	if constexpr (String<U>)
	{
		std::span<const std::byte> raw;
		in_.GetRaw(in_.remaining(), raw);
		value.assign(reinterpret_cast<const char*>(raw.data()), raw.size());
	}
	else if constexpr (Optional<U>)
	{
		if (in_.AtEnd())
		{
			value.reset();
			return;
		}
		Value(value.emplace(Make<typename U::value_type>()));
	}
	else if constexpr (UniquePtr<U>)
	{
		using E = typename U::element_type;
		if (in_.AtEnd())
		{
			value.reset();
			return;
		}
		if constexpr (IsPolymorphicTarget<E>())
		{
			std::uint64_t wanted;
			if (!GetVarint(wanted))
			{
				return;
			}
			const bool found = ReadObject(
			    value,
			    [&](std::uint32_t id, std::string_view)
			    { return id == wanted; },
			    [this](auto& derived) { this->Value(derived); });
			if (!found)
			{
				Fail(ErrorCode::kUnknownType, std::to_string(wanted));
			}
		}
		else
		{
			value.reset(new E(Make<E>()));
			Value(*value);
		}
	}
	else if constexpr (Variant<U>)
	{
		std::uint64_t index;
		if (!GetVarint(index))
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
			    ((index == I ? (Value(value.template emplace<I>(
			                        Make<std::variant_alternative_t<I, U>>())),
			                    true)
			                 : false) ||
			     ...));
		}(std::make_index_sequence<std::variant_size_v<U>>());
	}
	else if constexpr (FixedArray<U>)
	{
		// 要素がデータより多ければ、残りは初期値のまま。
		std::size_t index = 0;
		for (auto& element : value)
		{
			if (in_.AtEnd())
			{
				break;
			}
			Value(element);
			if (failed())
			{
				return PrependIndex(*error_, index);
			}
			++index;
		}
		if (!in_.AtEnd())
		{
			Fail(ErrorCode::kBadLength);
		}
	}
	else if constexpr (Container<U>)
	{
		value.clear();
		for (std::size_t index = 0; !in_.AtEnd(); ++index)
		{
			auto element = Make<ContainerElement<U>>();
			Value(element);
			if (failed())
			{
				return PrependIndex(*error_, index);
			}
			value.insert(value.end(), std::move(element));
		}
	}
	else if constexpr (TupleLike<U>)
	{
		std::apply([&](auto&... elements) { (Value(elements), ...); }, value);
	}
	else if constexpr (Record<U>)
	{
		std::vector<Entry> entries;
		while (!in_.AtEnd())
		{
			std::uint64_t key;
			if (!GetVarint(key))
			{
				return;
			}
			if ((key >> 2) > std::numeric_limits<std::uint32_t>::max())
			{
				return Fail(ErrorCode::kBadValue);
			}
			Entry entry{static_cast<std::uint32_t>(key >> 2),
			            static_cast<WireType>(key & 3),
			            {}};
			if (!Skip(entry.wire_type, entry.encoded))
			{
				return;
			}
			entries.push_back(entry);
		}
		EvolvingRecordReader record(*this, entries);
		Fields<U>::Visit(record, value);
	}
}

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_EVOLVING_H_
