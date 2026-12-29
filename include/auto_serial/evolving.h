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
// (varint) と値。
//
// データの先頭に、出てくる名前の表を 1 つ置く。名前の数 (varint) のあとに、
// 長さ (varint) と文字を、初めて出てきた順に並べる。そのあとに値が続く。
// 型は「名前と種類 (varint で (表の添字 << 2) | 種類)」と値の組を並べたもの。
// 名前はメンバーの名前で、基底クラスはその名前。仮想関数のある型を指す
// unique_ptr は、型の名前の添字 (varint) と値。
//
// 読むとき、知らない名前は種類から長さが分かるので飛ばし、データにない
// 名前のメンバーは初期値のままにする。メンバーは名前だけで見分けるので、
// 名前を変えたメンバーは別のメンバーになる。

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
#include <unordered_map>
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

// 書くときの名前の表。初めて出てきた順に添字を振る。
// 名前の文字はコピーしないので、書き終わるまで残る文字列を渡す。
class EvolvingNames
{
public:
	std::uint32_t IndexOf(std::string_view name)
	{
		const auto [found, added] = indices_.try_emplace(
		    name, static_cast<std::uint32_t>(names_.size()));
		if (added)
		{
			names_.push_back(name);
		}
		return found->second;
	}

	void WriteTo(ByteOutput& out) const
	{
		out.PutVarint(names_.size());
		for (const std::string_view name : names_)
		{
			out.PutVarint(name.size());
			out.PutRaw(name.data(), name.size());
		}
	}

private:
	std::unordered_map<std::string_view, std::uint32_t> indices_;
	std::vector<std::string_view> names_;
};

class EvolvingWriter;

class EvolvingRecordWriter
{
public:
	explicit EvolvingRecordWriter(EvolvingWriter& writer) noexcept
	    : writer_(writer)
	{
	}

	template <typename B, typename Self>
	void Base(std::string_view name, const Self& self);

	template <typename V>
	void Field(std::string_view name, const V& value);

	void Done() {}

private:
	EvolvingWriter& writer_;
};

class EvolvingWriter
{
public:
	// bytes には値だけを書く。名前の表は names に貯める。
	EvolvingWriter(std::vector<std::byte>& bytes, EvolvingNames& names) noexcept
	    : out_(bytes), names_(names)
	{
	}

	bool failed() const noexcept { return error_.has_value(); }
	std::optional<Error>& error() noexcept { return error_; }

	void Key(std::string_view name, WireType wire_type)
	{
		out_.PutVarint((static_cast<std::uint64_t>(names_.IndexOf(name)) << 2) |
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
			const bool found =
			    WriteObject(object,
			                [this](std::uint32_t, std::string_view name,
			                       const auto& derived)
			                {
				                out_.PutVarint(names_.IndexOf(name));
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
	EvolvingNames& names_;
	std::optional<Error> error_;
};

template <typename B, typename Self>
void EvolvingRecordWriter::Base(std::string_view name, const Self& self)
{
	writer_.Key(name, WireType::kBytes);
	writer_.Value(static_cast<const B&>(self));
}

template <typename V>
void EvolvingRecordWriter::Field(std::string_view name, const V& value)
{
	if (writer_.failed())
	{
		return;
	}
	writer_.Key(name, WireTypeOf<V>());
	writer_.Value(value);
	if (writer_.failed())
	{
		PrependField(*writer_.error(), name);
	}
}

class EvolvingReader
{
public:
	// bytes は名前の表のあとの値。names は表の名前。
	EvolvingReader(std::span<const std::byte> bytes,
	               std::span<const std::string_view> names) noexcept
	    : in_(bytes), names_(names)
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
			EvolvingReader inner(payload, names_);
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
		std::string_view name;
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

	// 表の添字を読んで、名前にする。
	bool GetName(std::uint64_t index, std::string_view& name)
	{
		if (index >= names_.size())
		{
			Fail(ErrorCode::kBadValue);
			return false;
		}
		name = names_[static_cast<std::size_t>(index)];
		return true;
	}

	ByteInput in_;
	std::span<const std::string_view> names_;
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
	void Base(std::string_view name, Self& self)
	{
		if (const EvolvingReader::Entry* found = Find(name))
		{
			Decode(*found, static_cast<B&>(self));
		}
	}

	template <typename V>
	void Field(std::string_view name, V& value)
	{
		if (reader_.failed())
		{
			return;
		}
		const EvolvingReader::Entry* found = Find(name);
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
	// 同じ名前が 2 つあれば、あとのものを使う。
	const EvolvingReader::Entry* Find(std::string_view name) const
	{
		const EvolvingReader::Entry* found = nullptr;
		for (const auto& entry : entries_)
		{
			if (entry.name == name)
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
		EvolvingReader inner(entry.encoded, reader_.names_);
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
			std::uint64_t index;
			std::string_view wanted;
			if (!GetVarint(index) || !GetName(index, wanted))
			{
				return;
			}
			const bool found = ReadObject(
			    value,
			    [&](std::uint32_t, std::string_view name)
			    { return name == wanted; },
			    [this](auto& derived) { this->Value(derived); });
			if (!found)
			{
				Fail(ErrorCode::kUnknownType, std::string(wanted));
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
			Entry entry{{}, static_cast<WireType>(key & 3), {}};
			if (!GetName(key >> 2, entry.name) ||
			    !Skip(entry.wire_type, entry.encoded))
			{
				return;
			}
			entries.push_back(entry);
		}
		EvolvingRecordReader record(*this, entries);
		Fields<U>::Visit(record, value);
	}
}

// 名前の表と値を bytes に書く。
template <typename T>
std::optional<Error> WriteEvolving(std::vector<std::byte>& bytes,
                                   const T& value)
{
	// 表は値を書き終わるまで決まらないので、値を別に書いてからつなぐ。
	std::vector<std::byte> body;
	EvolvingNames names;
	EvolvingWriter writer(body, names);
	writer.Value(value);
	if (writer.failed())
	{
		return std::move(writer.error());
	}
	ByteOutput out(bytes);
	names.WriteTo(out);
	bytes.insert(bytes.end(), body.begin(), body.end());
	return std::nullopt;
}

// 名前の表を読む。names は bytes の中を指す。
inline std::optional<Error> ReadEvolvingNames(
    ByteInput& in, std::vector<std::string_view>& names)
{
	// どの名前も長さの 1 バイト以上を使うので、残りのバイト数より多い数は
	// 壊れたデータとして弾く。
	std::uint64_t count;
	if (!in.GetVarint(count))
	{
		return Error{ErrorCode::kUnexpectedEnd, {}, {}};
	}
	if (count > in.remaining())
	{
		return Error{ErrorCode::kBadLength, {}, {}};
	}
	names.reserve(static_cast<std::size_t>(count));
	for (std::uint64_t i = 0; i < count; ++i)
	{
		std::uint64_t length;
		if (!in.GetVarint(length))
		{
			return Error{ErrorCode::kUnexpectedEnd, {}, {}};
		}
		std::span<const std::byte> raw;
		if (length > in.remaining() ||
		    !in.GetRaw(static_cast<std::size_t>(length), raw))
		{
			return Error{ErrorCode::kBadLength, {}, {}};
		}
		names.emplace_back(reinterpret_cast<const char*>(raw.data()),
		                   raw.size());
	}
	return std::nullopt;
}

// 名前の表と値を bytes から読む。
template <typename T>
std::optional<Error> ReadEvolving(std::span<const std::byte> bytes, T& value)
{
	ByteInput in(bytes);
	std::vector<std::string_view> names;
	if (auto error = ReadEvolvingNames(in, names); error.has_value())
	{
		return error;
	}
	EvolvingReader reader(bytes.subspan(in.position()), names);
	reader.Value(value);
	if (!reader.failed() && !reader.AtEnd())
	{
		reader.Fail(ErrorCode::kTrailingData);
	}
	return std::move(reader.error());
}

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_EVOLVING_H_
