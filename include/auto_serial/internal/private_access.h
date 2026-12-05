// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_INTERNAL_PRIVATE_ACCESS_H_
#define AUTO_SERIAL_INTERNAL_PRIVATE_ACCESS_H_

namespace auto_serial::internal
{

// private のメンバーを friend なしで読む手。生成ツールが書く。
//
// struct Boss_hp_ {};
// template struct Fill<Boss_hp_, &game::Boss::hp_>;
// ...self.*Get(Key<Boss_hp_>{})...
//
// 明示的なインスタンス化ではアクセスの検査がされないので、private のメンバーの
// ポインターを取れる。Get は friend なので修飾せずに呼ぶ
// (ADL でだけ見つかる)。
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wnon-template-friend"
#endif
template <typename Tag>
struct Key
{
	friend constexpr auto Get(Key);
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

template <typename Tag, auto Pointer>
struct Fill
{
	friend constexpr auto Get(Key<Tag>) { return Pointer; }
};

}  // namespace auto_serial::internal

#endif  // AUTO_SERIAL_INTERNAL_PRIVATE_ACCESS_H_
