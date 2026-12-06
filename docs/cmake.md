# CMake で使う

`auto_serial::auto_serial` をリンクする 1 行を書くと、ビルドのたびにコンパイルの前で `auto_serial_gen` が動きます。

## FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(AutoSerial
	GIT_REPOSITORY https://github.com/ramasuke/AutoSerial.git
	GIT_TAG v0.3.0)
FetchContent_MakeAvailable(AutoSerial)

add_executable(game main.cc boss.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
```

`auto_serial_gen` は、AutoSerial のソースから一緒にビルドされます。

## find_package

先に AutoSerial を入れます。

```
cmake -S AutoSerial -B build -DCMAKE_BUILD_TYPE=Release -DAUTO_SERIAL_BUILD_TESTS=OFF
cmake --build build
cmake --install build --prefix <入れる先>
```

使う側は `CMAKE_PREFIX_PATH` に入れる先を渡します。

```cmake
find_package(AutoSerial REQUIRED)

add_executable(game main.cc boss.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
```

## 何が起きるか

- 構成の最後に、`auto_serial::auto_serial` をリンクしたターゲットを探します。
- 見つけたターゲットごとに、そのソースのフォルダ (`CMakeLists.txt` のあるフォルダ) を読むステップを、ビルドの前に足します。
  - フォルダの外のヘッダーも、ターゲットのソースに書いてあれば読みます。
  - 中にある CMake のビルドのフォルダ (`CMakeCache.txt` があるフォルダ) と、名前が `.` で始まるフォルダは読みません。
- 生成物 `x.auto_serial.h` は元のヘッダーの隣にできます。
- メンバーの番号は `<ソースのフォルダ>/auto_serial.lock` に残ります。git にコミットしてください。
- ステップは毎回走りますが、変わっていないファイルは書き直さないので、コンパイルはやり直しになりません。

## 設定

ターゲットのプロパティで変えられます。

```cmake
set_target_properties(game PROPERTIES
	AUTO_SERIAL_LOCK_FILE ${CMAKE_SOURCE_DIR}/auto_serial.lock
	AUTO_SERIAL_IGNORE_MACROS "MY_API;MY_BODY")
```

| プロパティ | 既定 | 意味 |
|---|---|---|
| `AUTO_SERIAL_GENERATE` | `ON` | `OFF` で、このターゲットには生成のステップを足しません |
| `AUTO_SERIAL_LOCK_FILE` | `<ソースのフォルダ>/auto_serial.lock` | メンバーの番号のファイル |
| `AUTO_SERIAL_IGNORE_MACROS` | なし | メンバーを作らないマクロの名前のリスト |

## 気をつけること

- 同じフォルダの 2 つのターゲットがどちらもリンクすると、同じフォルダを 2 回読みます。結果は同じですが、`AUTO_SERIAL_GENERATE OFF` で片方を止められます。
- CMake 3.20 以上が要ります。
