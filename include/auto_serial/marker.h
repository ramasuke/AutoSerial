// SPDX-License-Identifier: MIT
#ifndef AUTO_SERIAL_MARKER_H_
#define AUTO_SERIAL_MARKER_H_

#include "auto_serial/fields.h"

// 生成ツールが読む印。コンパイラから見ると何もない。
//   AUTO_SERIAL       型に付ける。メンバーの番号は auto_serial.lock に残り、
//                     メンバーを足し引きしても古いデータを読める。
//   AUTO_SERIAL_SKIP  メンバーに付ける。そのメンバーは書かない。
#define AUTO_SERIAL
#define AUTO_SERIAL_SKIP

#endif  // AUTO_SERIAL_MARKER_H_
