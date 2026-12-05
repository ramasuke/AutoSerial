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
//         visitor.template Base<game::Enemy>(self);
//         visitor.Field("hp_", self.hp_);
//         visitor.Done();
//     }
// };
//
// AUTO_SERIAL_EVOLVING の型では、Field の最初に番号を渡す。
//   visitor.Field(1, "hp_", self.hp_);
template <typename T>
struct Fields;

template <typename T>
concept Record = requires { sizeof(Fields<std::remove_cv_t<T>>); };

}  // namespace auto_serial

// friend なしの手 (internal/private_access.h) が使えないときの逃げ道。
// 型の中に書くと、生成コードが private のメンバーを直に読める。
#define AUTO_SERIAL_FRIEND(Type) friend struct ::auto_serial::Fields<Type>

#endif  // AUTO_SERIAL_FIELDS_H_
