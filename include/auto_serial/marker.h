// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_MARKER_H_
#define AUTO_SERIAL_MARKER_H_

#include "auto_serial/fields.h"

// 生成ツールが読む印。コンパイラから見ると何もない。
//   AUTO_SERIAL_SKIP  メンバーに付ける。そのメンバーは書かない。
// 型に付ける印 AUTO_SERIAL_CLASS(Type) は fields.h にある。
#define AUTO_SERIAL_SKIP

#endif  // AUTO_SERIAL_MARKER_H_
