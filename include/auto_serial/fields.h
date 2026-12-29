// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_FIELDS_H_
#define AUTO_SERIAL_FIELDS_H_

#include <type_traits>

namespace auto_serial
{

// 印を付けた型ごとに、生成ツールが特殊化を書く。
//
// template <>
// struct auto_serial::Fields<game::Boss>
// {
//     template <typename Visitor, typename Self>
//     static constexpr void Visit(Visitor&& visitor, Self&& self)
//     {
//         visitor.template Base<game::Enemy>(2, "Enemy", self);
//         visitor.Field(1, "hp_", self.hp_);
//         visitor.Done();
//     }
// };
//
// Base と Field の最初の引数は、auto_serial.lock に残した基底クラスと
// メンバーの番号。
//
// 継承に関わる型 (基底クラスか派生クラスか仮想関数がある型) には、
// std::unique_ptr で使う次の定数も書く。
//     static constexpr std::uint32_t kTypeId = 2;  // lock の型の番号
//     static constexpr std::string_view kTypeName = "game::Boss";
//     static constexpr bool kHasDerived = false;
template <typename T>
struct Fields;

// 派生クラスのある型ごとに、生成ツールが x.poly.auto_serial.h に
// 特殊化を書く。その型自身と、孫まで含む派生クラスを並べる。
//
// template <>
// struct auto_serial::Derived<game::Enemy>
// {
//     template <typename Visitor>
//     static constexpr void Visit(Visitor&& visitor)
//     {
//         visitor.template Type<game::Enemy>(1, "game::Enemy");
//         visitor.template Type<game::Boss>(2, "game::Boss");
//     }
// };
template <typename T>
struct Derived;

template <typename T>
concept Record = requires { sizeof(Fields<std::remove_cv_t<T>>); };

namespace internal
{

struct Constructor;

// AUTO_SERIAL_CLASS が足すコンストラクタの引数。Constructor だけが作れる。
class Access
{
	friend struct Constructor;
	Access() = default;
};

// 印を付けた型を、読み込む先として作る。
struct Constructor
{
	template <typename T>
	static constexpr T Make()
	{
		return T(Access{});
	}
};

}  // namespace internal

}  // namespace auto_serial

// 型の中に書く印。生成ツールがこれを見つけて、その型のメンバーを拾う。
// 生成コードは private のメンバーを直に読み、ライブラリは Access を取る
// コンストラクタで読み込む先を作る。
#define AUTO_SERIAL_CLASS(Type)                  \
	friend ::auto_serial::internal::Constructor; \
	friend struct ::auto_serial::Fields<Type>;   \
	explicit Type(::auto_serial::internal::Access) {}

#endif  // AUTO_SERIAL_FIELDS_H_
