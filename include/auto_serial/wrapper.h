// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_WRAPPER_H_
#define AUTO_SERIAL_WRAPPER_H_

#include <type_traits>

namespace auto_serial
{

// 値を 1 つ包む型を、中の値として読み書きさせる。使う側が特殊化する。
// 3 つの形式とも、中の値だけを書いたときと同じバイト・同じ JSON になる。
//
// template <>
// struct auto_serial::Wrapper<Meter>
// {
//     using Inner = int;
//     static const Inner& Get(const Meter& meter) { return meter.raw(); }
//     static Meter From(Inner inner) { return Meter(inner); }
// };
//
// Get は参照でも値でも返せる。Inner はコピーできる型にする。読むときは
// Get で今の値を写し、それに読み込んでから From で戻す。
template <typename T>
struct Wrapper;

template <typename T>
concept Wrapped = requires { sizeof(Wrapper<std::remove_cv_t<T>>); };

}  // namespace auto_serial

#endif  // AUTO_SERIAL_WRAPPER_H_
