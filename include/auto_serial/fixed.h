// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_FIXED_H_
#define AUTO_SERIAL_FIXED_H_

// 固定の形式。同じ型の定義どうし (同じビルドのプロセス間の通信など) で使う。
//
// 先頭に型の形のハッシュ (8 バイト) を置き、あとは値だけを並べる。
// 整数と小数はリトルエンディアンの固定の幅、bool は 1 バイト、
// 文字列と入れ物は要素の数 (varint) のあとに中身、optional は 1 バイトの
// 有無のあとに中身、variant は添字 (varint) のあとに中身。unique_ptr は
// optional と同じで、仮想関数のある型を指すなら中身の前に型の番号 (varint)。
// 固定の数の配列と pair・tuple は中身だけ。メンバーの名前は書かない。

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

template <typename T>
inline constexpr char kTypeIdentity = 0;

// メンバーの名前と型から、型の形のハッシュを作る。
// メンバーを辿るには実物が要るので、型ごとに既定の値を 1 つ作って Visit する。
class ShapeHasher
{
public:
	template <typename T>
	void Type()
	{
		using U = std::remove_cv_t<T>;
		RequireSerializable<U>();
		if constexpr (Wrapped<U>)
		{
			// 包む型の名前は混ぜない。中の型と同じ形になる。
			Type<InnerOf<U>>();
		}
		else if constexpr (Boolean<U>)
		{
			hash_.Mix("bool");
		}
		else if constexpr (Integer<U>)
		{
			hash_.Mix(std::is_signed_v<U> ? "int" : "uint");
			hash_.Mix(sizeof(U));
		}
		else if constexpr (Enum<U>)
		{
			hash_.Mix("enum");
			Type<std::underlying_type_t<U>>();
		}
		else if constexpr (Float<U>)
		{
			hash_.Mix("float");
			hash_.Mix(sizeof(U));
		}
		else if constexpr (String<U>)
		{
			hash_.Mix("string");
		}
		else if constexpr (Optional<U>)
		{
			hash_.Mix("optional");
			Type<typename U::value_type>();
		}
		else if constexpr (UniquePtr<U>)
		{
			using E = typename U::element_type;
			if constexpr (IsPolymorphicTarget<E>())
			{
				PolymorphicType<E>();
			}
			else
			{
				hash_.Mix("pointer");
				Type<E>();
			}
		}
		else if constexpr (Variant<U>)
		{
			hash_.Mix("variant");
			hash_.Mix(std::variant_size_v<U>);
			[&]<std::size_t... I>(std::index_sequence<I...>) {
				(Type<std::variant_alternative_t<I, U>>(), ...);
			}(std::make_index_sequence<std::variant_size_v<U>>());
		}
		else if constexpr (FixedArray<U>)
		{
			hash_.Mix("array");
			hash_.Mix(kArraySize<U>);
			Type<ArrayElement<U>>();
		}
		else if constexpr (TupleLike<U>)
		{
			hash_.Mix("tuple");
			hash_.Mix(std::tuple_size_v<U>);
			[&]<std::size_t... I>(std::index_sequence<I...>) {
				(Type<std::tuple_element_t<I, U>>(), ...);
			}(std::make_index_sequence<std::tuple_size_v<U>>());
		}
		else if constexpr (Container<U>)
		{
			hash_.Mix("container");
			Type<ContainerElement<U>>();
		}
		else if constexpr (Record<U>)
		{
			RecordType<U>(nullptr);
		}
	}

	template <typename B, typename Self>
	void Base(std::uint32_t, std::string_view, const Self& self)
	{
		hash_.Mix("base");
		if constexpr (Record<B>)
		{
			// 抽象クラスは作れないので、派生クラスの実物の中のものを使う。
			RecordType<B>(&static_cast<const B&>(self));
		}
		else
		{
			Type<B>();
		}
	}

	template <typename V>
	void Field(std::uint32_t, std::string_view name, const V&)
	{
		hash_.Mix(name);
		Type<V>();
	}

	void Done() {}

	std::uint64_t value() const noexcept { return hash_.value(); }

private:
	// 派生クラスの番号・名前・形を混ぜる。
	class DerivedHasher
	{
	public:
		explicit DerivedHasher(ShapeHasher& hasher) noexcept : hasher_(hasher)
		{
		}

		template <typename D>
		void Type(std::uint32_t id, std::string_view name)
		{
			hasher_.hash_.Mix(id);
			hasher_.hash_.Mix(name);
			if constexpr (!std::is_abstract_v<D>)
			{
				hasher_.template Type<D>();
			}
		}

	private:
		ShapeHasher& hasher_;
	};

	template <typename T>
	void PolymorphicType()
	{
		hash_.Mix("polymorphic");
		// 派生クラスどうしが同じ基底を指すと組み合わせの数だけ辿ってしまう
		// ので、1 つの基底の一覧は 1 度だけ辿り、2 度目からは何番目に
		// 見たものかだけを混ぜる。
		const void* identity = &kTypeIdentity<T>;
		for (std::size_t i = 0; i < polymorphic_.size(); ++i)
		{
			if (polymorphic_[i] == identity)
			{
				hash_.Mix("seen");
				hash_.Mix(i);
				return;
			}
		}
		polymorphic_.push_back(identity);
		DerivedHasher derived(*this);
		VisitTypes<T>(derived);
		hash_.Mix("end");
	}

	// existing がなければ、既定の値を作って辿る。
	template <typename T>
	void RecordType(const T* existing)
	{
		// 自分を含む型 (木の節など) で止まらないよう、辿っている途中の型は
		// 何段上かだけを混ぜる。
		const void* identity = &kTypeIdentity<T>;
		for (std::size_t i = 0; i < stack_.size(); ++i)
		{
			if (stack_[i] == identity)
			{
				hash_.Mix("recursion");
				hash_.Mix(stack_.size() - i);
				return;
			}
		}
		stack_.push_back(identity);
		hash_.Mix("record");
		if (existing != nullptr)
		{
			Fields<T>::Visit(*this, *existing);
		}
		else if constexpr (!std::is_abstract_v<T>)
		{
			const T instance = Make<T>();
			Fields<T>::Visit(*this, instance);
		}
		hash_.Mix("end");
		stack_.pop_back();
	}

	Fnv1a hash_;
	std::vector<const void*> stack_;
	std::vector<const void*> polymorphic_;
};

template <typename T>
std::uint64_t ShapeOf()
{
	static const std::uint64_t shape = []
	{
		ShapeHasher hasher;
		hasher.Type<T>();
		return hasher.value();
	}();
	return shape;
}

class FixedWriter
{
public:
	explicit FixedWriter(std::vector<std::byte>& bytes) noexcept : out_(bytes)
	{
	}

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
			out_.PutByte(value ? 1 : 0);
		}
		else if constexpr (Integer<U> || Enum<U>)
		{
			out_.PutLittle(static_cast<UnsignedOf<U>>(value));
		}
		else if constexpr (std::is_same_v<U, float>)
		{
			out_.PutLittle(std::bit_cast<std::uint32_t>(value));
		}
		else if constexpr (std::is_same_v<U, double>)
		{
			out_.PutLittle(std::bit_cast<std::uint64_t>(value));
		}
		else if constexpr (String<U>)
		{
			out_.PutVarint(value.size());
			out_.PutRaw(value.data(), value.size());
		}
		else if constexpr (Optional<U>)
		{
			out_.PutByte(value.has_value() ? 1 : 0);
			if (value.has_value())
			{
				Value(*value);
			}
		}
		else if constexpr (UniquePtr<U>)
		{
			out_.PutByte(value != nullptr ? 1 : 0);
			if (value != nullptr)
			{
				Pointee(*value);
			}
		}
		else if constexpr (Variant<U>)
		{
			// 例外を使わないので、値のない variant は来ない前提。
			out_.PutVarint(value.index());
			std::visit([&](const auto& alternative) { Value(alternative); },
			           value);
		}
		else if constexpr (FixedArray<U>)
		{
			Elements(value);
		}
		else if constexpr (TupleLike<U>)
		{
			std::apply([&](const auto&... elements) { (Value(elements), ...); },
			           value);
		}
		else if constexpr (Container<U>)
		{
			out_.PutVarint(value.size());
			Elements(value);
		}
		else if constexpr (Record<U>)
		{
			Fields<U>::Visit(*this, value);
		}
	}

	template <typename B, typename Self>
	void Base(std::uint32_t, std::string_view, const Self& self)
	{
		Value(static_cast<const B&>(self));
	}

	template <typename V>
	void Field(std::uint32_t, std::string_view name, const V& value)
	{
		if (failed())
		{
			return;
		}
		Value(value);
		if (failed())
		{
			PrependField(*error_, name);
		}
	}

	void Done() {}

private:
	template <typename U>
	void Elements(const U& value)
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

class FixedReader
{
public:
	explicit FixedReader(std::span<const std::byte> bytes) noexcept : in_(bytes)
	{
	}

	bool failed() const noexcept { return error_.has_value(); }
	const std::optional<Error>& error() const noexcept { return error_; }
	ByteInput& input() noexcept { return in_; }

	void Fail(ErrorCode code, std::string detail = {})
	{
		if (!failed())
		{
			error_ = Error{code, {}, std::move(detail)};
		}
	}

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
			std::uint8_t byte;
			if (!in_.GetByte(byte))
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			if (byte > 1)
			{
				return Fail(ErrorCode::kBadValue);
			}
			value = byte == 1;
		}
		else if constexpr (Integer<U> || Enum<U>)
		{
			UnsignedOf<U> bits;
			if (!in_.GetLittle(bits))
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			value = static_cast<U>(bits);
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
		else if constexpr (String<U>)
		{
			std::size_t size;
			if (!GetCount(size))
			{
				return;
			}
			std::span<const std::byte> raw;
			in_.GetRaw(size, raw);
			value.assign(reinterpret_cast<const char*>(raw.data()), raw.size());
		}
		else if constexpr (Optional<U>)
		{
			bool present;
			if (!GetPresence(present))
			{
				return;
			}
			if (!present)
			{
				value.reset();
				return;
			}
			Value(value.emplace(Make<typename U::value_type>()));
		}
		else if constexpr (UniquePtr<U>)
		{
			using E = typename U::element_type;
			bool present;
			if (!GetPresence(present))
			{
				return;
			}
			if (!present)
			{
				value.reset();
				return;
			}
			if constexpr (IsPolymorphicTarget<E>())
			{
				std::uint64_t wanted;
				if (!in_.GetVarint(wanted))
				{
					return Fail(ErrorCode::kUnexpectedEnd);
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
			if (!in_.GetVarint(index))
			{
				return Fail(ErrorCode::kUnexpectedEnd);
			}
			if (index >= std::variant_size_v<U>)
			{
				return Fail(ErrorCode::kBadValue);
			}
			[&]<std::size_t... I>(std::index_sequence<I...>)
			{
				static_cast<void>(
				    ((index == I
				          ? (Value(value.template emplace<I>(
				                 Make<std::variant_alternative_t<I, U>>())),
				             true)
				          : false) ||
				     ...));
			}(std::make_index_sequence<std::variant_size_v<U>>());
		}
		else if constexpr (FixedArray<U>)
		{
			std::size_t index = 0;
			for (auto& element : value)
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
			std::apply([&](auto&... elements) { (Value(elements), ...); },
			           value);
		}
		else if constexpr (Container<U>)
		{
			std::size_t size;
			if (!GetCount(size))
			{
				return;
			}
			value.clear();
			for (std::size_t i = 0; i < size; ++i)
			{
				auto element = Make<ContainerElement<U>>();
				Value(element);
				if (failed())
				{
					return PrependIndex(*error_, i);
				}
				value.insert(value.end(), std::move(element));
			}
		}
		else if constexpr (Record<U>)
		{
			Fields<U>::Visit(*this, value);
		}
	}

	template <typename B, typename Self>
	void Base(std::uint32_t, std::string_view, Self& self)
	{
		Value(static_cast<B&>(self));
	}

	template <typename V>
	void Field(std::uint32_t, std::string_view name, V& value)
	{
		if (failed())
		{
			return;
		}
		Value(value);
		if (failed())
		{
			PrependField(*error_, name);
		}
	}

	void Done() {}

private:
	// optional と unique_ptr の、中身があるかどうかの 1 バイト。
	bool GetPresence(bool& present)
	{
		std::uint8_t flag;
		if (!in_.GetByte(flag))
		{
			Fail(ErrorCode::kUnexpectedEnd);
			return false;
		}
		if (flag > 1)
		{
			Fail(ErrorCode::kBadValue);
			return false;
		}
		present = flag == 1;
		return true;
	}

	// 要素の数を読む。どの要素も 1 バイト以上なので、残りのバイト数より
	// 多い数は壊れたデータとして弾く (大きすぎる数で回り続けないように)。
	bool GetCount(std::size_t& size)
	{
		std::uint64_t count;
		if (!in_.GetVarint(count))
		{
			Fail(ErrorCode::kUnexpectedEnd);
			return false;
		}
		if (count > in_.remaining())
		{
			Fail(ErrorCode::kBadLength);
			return false;
		}
		size = static_cast<std::size_t>(count);
		return true;
	}

	ByteInput in_;
	std::optional<Error> error_;
};

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_FIXED_H_
