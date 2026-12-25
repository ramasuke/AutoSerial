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
template <typename T>
struct Fields;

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
