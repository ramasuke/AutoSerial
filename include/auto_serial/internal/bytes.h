// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_INTERNAL_BYTES_H_
#define AUTO_SERIAL_INTERNAL_BYTES_H_

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace auto_serial::internal
{

inline constexpr std::size_t kMaxVarintBytes = 10;

constexpr std::uint64_t ZigZag(std::int64_t value) noexcept
{
	return (static_cast<std::uint64_t>(value) << 1) ^
	       static_cast<std::uint64_t>(value >> 63);
}

constexpr std::int64_t UnZigZag(std::uint64_t value) noexcept
{
	return static_cast<std::int64_t>(value >> 1) ^
	       -static_cast<std::int64_t>(value & 1);
}

class ByteOutput
{
public:
	explicit ByteOutput(std::vector<std::byte>& bytes) noexcept : bytes_(bytes)
	{
	}

	std::size_t size() const noexcept { return bytes_.size(); }

	void PutByte(std::uint8_t value) { bytes_.push_back(std::byte{value}); }

	void PutRaw(const void* data, std::size_t size)
	{
		const auto* begin = static_cast<const std::byte*>(data);
		bytes_.insert(bytes_.end(), begin, begin + size);
	}

	// リトルエンディアンで書く。
	template <typename U>
	    requires std::is_unsigned_v<U>
	void PutLittle(U value)
	{
		if constexpr (std::endian::native == std::endian::little)
		{
			PutRaw(&value, sizeof(U));
		}
		else
		{
			for (std::size_t i = 0; i < sizeof(U); ++i)
			{
				PutByte(static_cast<std::uint8_t>(value >> (i * 8)));
			}
		}
	}

	void PutVarint(std::uint64_t value)
	{
		std::uint8_t buffer[kMaxVarintBytes];
		const std::size_t size = EncodeVarint(value, buffer);
		PutRaw(buffer, size);
	}

	// 長さを前に置く値を書くための手。まず 1 バイトの場所を取って中身を書き、
	// あとで長さを入れる。長さが 128 以上のときだけ、足りない分を挿す。
	std::size_t BeginLength()
	{
		PutByte(0);
		return bytes_.size();
	}

	void EndLength(std::size_t start)
	{
		const std::uint64_t length = bytes_.size() - start;
		std::uint8_t buffer[kMaxVarintBytes];
		const std::size_t size = EncodeVarint(length, buffer);
		bytes_[start - 1] = std::byte{buffer[0]};
		if (size > 1)
		{
			const auto* extra = reinterpret_cast<const std::byte*>(buffer + 1);
			bytes_.insert(bytes_.begin() + static_cast<std::ptrdiff_t>(start),
			              extra, extra + (size - 1));
		}
	}

private:
	static std::size_t EncodeVarint(std::uint64_t value,
	                                std::uint8_t* buffer) noexcept
	{
		std::size_t size = 0;
		while (value >= 0x80)
		{
			buffer[size++] = static_cast<std::uint8_t>(value | 0x80);
			value >>= 7;
		}
		buffer[size++] = static_cast<std::uint8_t>(value);
		return size;
	}

	std::vector<std::byte>& bytes_;
};

// 読む位置を持つだけ。失敗は false で返し、エラーの組み立ては呼ぶ側がする。
class ByteInput
{
public:
	explicit ByteInput(std::span<const std::byte> bytes) noexcept
	    : bytes_(bytes)
	{
	}

	std::size_t remaining() const noexcept { return bytes_.size() - position_; }
	std::size_t position() const noexcept { return position_; }

	// from から今の位置までに読んだバイト。
	std::span<const std::byte> Since(std::size_t from) const noexcept
	{
		return bytes_.subspan(from, position_ - from);
	}

	bool AtEnd() const noexcept { return position_ == bytes_.size(); }

	bool GetByte(std::uint8_t& value) noexcept
	{
		if (AtEnd())
		{
			return false;
		}
		value = static_cast<std::uint8_t>(bytes_[position_++]);
		return true;
	}

	bool GetRaw(std::size_t size, std::span<const std::byte>& out) noexcept
	{
		if (size > remaining())
		{
			return false;
		}
		out = bytes_.subspan(position_, size);
		position_ += size;
		return true;
	}

	template <typename U>
	    requires std::is_unsigned_v<U>
	bool GetLittle(U& value) noexcept
	{
		if (sizeof(U) > remaining())
		{
			return false;
		}
		if constexpr (std::endian::native == std::endian::little)
		{
			std::memcpy(&value, bytes_.data() + position_, sizeof(U));
		}
		else
		{
			value = 0;
			for (std::size_t i = 0; i < sizeof(U); ++i)
			{
				value |= static_cast<U>(static_cast<U>(bytes_[position_ + i])
				                        << (i * 8));
			}
		}
		position_ += sizeof(U);
		return true;
	}

	// 途中で終わっているか、64 ビットに入らないときは false。
	bool GetVarint(std::uint64_t& value) noexcept
	{
		value = 0;
		for (std::size_t i = 0; i < kMaxVarintBytes; ++i)
		{
			std::uint8_t byte;
			if (!GetByte(byte))
			{
				return false;
			}
			if (i == kMaxVarintBytes - 1 && byte > 1)
			{
				return false;
			}
			value |= static_cast<std::uint64_t>(byte & 0x7F) << (i * 7);
			if ((byte & 0x80) == 0)
			{
				return true;
			}
		}
		return false;
	}

private:
	std::span<const std::byte> bytes_;
	std::size_t position_ = 0;
};

// 型の形のハッシュに使う FNV-1a。
class Fnv1a
{
public:
	void Mix(std::string_view text) noexcept
	{
		for (const char c : text)
		{
			MixByte(static_cast<std::uint8_t>(c));
		}
		MixByte(0);
	}

	void Mix(std::uint64_t value) noexcept
	{
		for (int i = 0; i < 8; ++i)
		{
			MixByte(static_cast<std::uint8_t>(value >> (i * 8)));
		}
	}

	std::uint64_t value() const noexcept { return hash_; }

private:
	void MixByte(std::uint8_t byte) noexcept
	{
		hash_ ^= byte;
		hash_ *= 0x100000001B3ull;
	}

	std::uint64_t hash_ = 0xCBF29CE484222325ull;
};

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_INTERNAL_BYTES_H_
