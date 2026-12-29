// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_INTERNAL_POINTER_H_
#define AUTO_SERIAL_INTERNAL_POINTER_H_

// std::unique_ptr<T> の指す先を、実際の型 (派生クラス) で読み書きする。
//
// T に仮想関数があれば、型の名前 (固定の形式では一覧の中の順番) を付けて
// 書く。名前は生成ツールが Fields<T> に、派生クラスの一覧は
// x.poly.auto_serial.h の Derived<T> に書く。
// T に仮想関数がなければ、T のまま書く (std::optional と同じ形)。

#include <cstdint>
#include <memory>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>

#include "auto_serial/fields.h"
#include "auto_serial/traits.h"

namespace auto_serial::internal
{

// 生成ツールが型の名前を書いた型。
template <typename T>
concept Named = requires { Fields<T>::kTypeName; };

template <typename T>
concept HasDerivedList = requires { sizeof(Derived<T>); };

// 指す先に、型の名前か順番を付けて書くか。
// 派生クラスを正しく書けない組み合わせは、ここでコンパイルを止める。
template <typename T>
constexpr bool IsPolymorphicTarget()
{
	if constexpr (Named<T>)
	{
		static_assert(
		    !Fields<T>::kHasDerived || std::has_virtual_destructor_v<T>,
		    "auto_serial: std::unique_ptr to a class that has derived classes "
		    "needs a virtual destructor in the class.");
		static_assert(
		    !Fields<T>::kHasDerived || !std::is_polymorphic_v<T> ||
		        HasDerivedList<T>,
		    "auto_serial: std::unique_ptr to a class that has derived classes "
		    "needs the list of them. Include its .poly.auto_serial.h.");
	}
	else
	{
		static_assert(
		    !std::is_polymorphic_v<T>,
		    "auto_serial: std::unique_ptr to a class with virtual functions "
		    "needs a type name. Mark the class with AUTO_SERIAL_CLASS and "
		    "include its .auto_serial.h. Class templates are not supported.");
	}
	return std::is_polymorphic_v<T>;
}

// T と、その派生クラスの全部について visitor.Type<D>(名前) を呼ぶ。
template <typename T, typename Visitor>
void VisitTypes(Visitor& visitor)
{
	if constexpr (HasDerivedList<T>)
	{
		Derived<T>::Visit(visitor);
	}
	else if constexpr (Named<T>)
	{
		visitor.template Type<T>(Fields<T>::kTypeName);
	}
}

// 作れて、T のポインタで持てる型。private の継承などは持てない。
template <typename D, typename T>
inline constexpr bool kCreatable =
    !std::is_abstract_v<D> && std::is_convertible_v<D*, T*>;

template <typename T, typename Write>
class ObjectVisitor
{
public:
	ObjectVisitor(const T& object, Write& write) noexcept
	    : object_(object), write_(write)
	{
	}

	bool found() const noexcept { return found_; }

	template <typename D>
	void Type(std::string_view name)
	{
		const std::uint32_t index = next_index_++;
		if constexpr (kCreatable<D, T>)
		{
			if (!found_ && typeid(object_) == typeid(D))
			{
				found_ = true;
				// 仮想継承では static_cast で下りられない。
				write_(index, name, *dynamic_cast<const D*>(&object_));
			}
		}
	}

private:
	const T& object_;
	Write& write_;
	std::uint32_t next_index_ = 0;
	bool found_ = false;
};

// object の実際の型を探し、write(順番, 名前, 派生クラスの参照) を呼ぶ。
// 順番は一覧の中で何番目か (0 から)。作れない型も数える。
// 一覧にない型なら false。
template <typename T, typename Write>
bool WriteObject(const T& object, Write write)
{
	ObjectVisitor<T, Write> visitor(object, write);
	VisitTypes<T>(visitor);
	return visitor.found();
}

template <typename T, typename Match, typename Read>
class ObjectCreator
{
public:
	ObjectCreator(std::unique_ptr<T>& result, Match& match, Read& read) noexcept
	    : result_(result), match_(match), read_(read)
	{
	}

	bool found() const noexcept { return found_; }

	template <typename D>
	void Type(std::string_view name)
	{
		const std::uint32_t index = next_index_++;
		if constexpr (kCreatable<D, T>)
		{
			if (!found_ && match_(index, name))
			{
				found_ = true;
				std::unique_ptr<D> object(new D(Make<D>()));
				read_(*object);
				result_ = std::move(object);
			}
		}
	}

private:
	std::unique_ptr<T>& result_;
	Match& match_;
	Read& read_;
	std::uint32_t next_index_ = 0;
	bool found_ = false;
};

// match(順番, 名前) が true の型を作り、read(派生クラスの参照) で中身を読んで
// result に入れる。一覧にない型なら false。
template <typename T, typename Match, typename Read>
bool ReadObject(std::unique_ptr<T>& result, Match match, Read read)
{
	ObjectCreator<T, Match, Read> creator(result, match, read);
	VisitTypes<T>(creator);
	return creator.found();
}

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_INTERNAL_POINTER_H_
