#ifndef AUTO_SERIAL_MARKER_H_
#define AUTO_SERIAL_MARKER_H_

#include "auto_serial/fields.h"

// 生成ツールが読む印。コンパイラから見ると何もない。
//   AUTO_SERIAL           型に付ける。メンバーを並べて書く。
//   AUTO_SERIAL_EVOLVING  型に付ける。メンバーに番号を振り、足し引きできる。
//   AUTO_SERIAL_SKIP      メンバーに付ける。そのメンバーは書かない。
#define AUTO_SERIAL
#define AUTO_SERIAL_EVOLVING
#define AUTO_SERIAL_SKIP

#endif  // AUTO_SERIAL_MARKER_H_
