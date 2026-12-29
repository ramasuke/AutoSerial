# AutoSerial

[English](README.md)

メンバーの一覧を手で書かない、C++20 のシリアライズです。

## 使い方

### 1. 入れる

| 使っているもの | やること |
|---|---|
| Visual Studio | NuGet のパッケージ `AutoSerial` を入れる |
| CMake | [CMake (FetchContent)](#cmake-fetchcontent) の 5 行を足す |
| vcpkg・Conan | [導入](#導入) を見る |

### 2. 型の中に `AUTO_SERIAL_CLASS` を書く

```cpp
// boss.h
#include <string>
#include <utility>
#include <vector>

#include "auto_serial/marker.h"

struct Boss
{
	AUTO_SERIAL_CLASS(Boss)
	Boss(int hp, std::string name) : hp(hp), name(std::move(name)) {}

	int hp = 0;
	std::string name;
};

struct Stage
{
	AUTO_SERIAL_CLASS(Stage)
	Stage() = default;

	std::vector<Boss> bosses;
	float time = 0.0f;
};
```

### 3. ビルドする

ビルドすると、`boss.h` の隣に `boss.auto_serial.h` ができます。手で何かを実行する必要はありません。

### 4. 書いて、読む

`auto_serial/auto_serial.h` と、できたヘッダーを include します。

```cpp
// main.cc
#include "auto_serial/auto_serial.h"
#include "boss.auto_serial.h"

int main()
{
	Stage stage;
	stage.bosses.push_back({100, "first"});
	stage.time = 1.5f;

	// 書く。結果の中身は std::vector<std::byte>。
	auto bytes = auto_serial::Write(stage);
	if (!bytes)
	{
		return 1;
	}

	// 読み戻す。
	auto loaded = auto_serial::Read<Stage>(*bytes);
	if (!loaded)
	{
		return 1;
	}
	return loaded->bosses.size() == 1 ? 0 : 1;
}
```

### 次にやりたくなること

ファイルに保存して、読み込む:

```cpp
auto bytes = auto_serial::Write(stage);
std::ofstream("stage.bin", std::ios::binary)
    .write(reinterpret_cast<const char*>(bytes->data()), bytes->size());

std::ifstream file("stage.bin", std::ios::binary);
std::vector<char> data(std::istreambuf_iterator<char>(file), {});
auto loaded = auto_serial::Read<Stage>(std::as_bytes(std::span(data)));
```

JSON にする:

```cpp
auto json = auto_serial::ToJson(stage);            // 中身は std::string
auto loaded = auto_serial::FromJson<Stage>(*json);
```

失敗した理由を見る:

```cpp
auto loaded = auto_serial::Read<Stage>(data);
if (!loaded)
{
	std::cerr << auto_serial::ToString(loaded.error()) << '\n';  // bosses[2].hp: type mismatch
}
```

書かないメンバーを作る:

```cpp
struct Boss
{
	AUTO_SERIAL_CLASS(Boss)

	int hp = 0;
	AUTO_SERIAL_SKIP int cached_damage = 0;  // 書かれない
};
```

private のメンバーを持つクラスに使う。足すものはありません:

```cpp
class Boss
{
	AUTO_SERIAL_CLASS(Boss)

public:
	Boss(int hp, std::string name);

private:
	int hp_ = 0;
	std::string name_;
};
```

両側が同じビルドのとき (通信、キャッシュ) に、データを小さくする:

```cpp
auto bytes = auto_serial::Write<auto_serial::Fixed>(stage);
auto loaded = auto_serial::Read<Stage, auto_serial::Fixed>(*bytes);
```

基底クラスのポインタで、派生クラスを保存する:

```cpp
// enemy.h
struct Enemy
{
	AUTO_SERIAL_CLASS(Enemy)
	Enemy() = default;
	virtual ~Enemy() = default;

	int hp = 0;
};

// stage.h
struct Stage
{
	AUTO_SERIAL_CLASS(Stage)
	Stage() = default;

	std::vector<std::unique_ptr<Enemy>> enemies;  // Boss なども入れられる
};

// main.cc
#include "enemy.poly.auto_serial.h"
#include "stage.auto_serial.h"
```

`Enemy` と派生クラスに `AUTO_SERIAL_CLASS` を書き、`Write` や `Read` を呼ぶところで `enemy.poly.auto_serial.h` を include します。派生クラスの登録は要りません。細かい決まりは[基底クラスのポインタ](#基底クラスのポインタ)にあります。

メンバーを足す・消す: 構造体を書き換えてビルドするだけです。その前に書いたデータも読めます。足したメンバーは既定の値のままになります。

ここから下は、調べるための資料です。

## 導入

どれか 1 つを選びます。どれでも、コンパイルの前に生成がひとりでに走ります。

### NuGet (Visual Studio)

nuget.org のパッケージ `AutoSerial` を入れます。プロジェクトを右クリックして **NuGet パッケージの管理** を開き、`AutoSerial` を探して **インストール** を押します。

include のパスと、プロジェクトのヘッダー (`ClInclude`) を読むビルドのステップが入ります。パッケージのツールは x64 の Windows 用の exe です。設定は [docs/nuget.md](docs/nuget.md) にあります。

### CMake (FetchContent)

```cmake
include(FetchContent)
FetchContent_Declare(AutoSerial
	GIT_REPOSITORY https://github.com/ramasuke/AutoSerial.git
	GIT_TAG v0.7.0)
FetchContent_MakeAvailable(AutoSerial)

add_executable(game main.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
```

書くのは `auto_serial::auto_serial` をリンクする 1 行だけです。ツールはプロジェクトと一緒にソースからビルドされ、ターゲットのソースのフォルダを読むステップがビルドの前に入ります。設定は [docs/cmake.md](docs/cmake.md) にあります。

### CMake (find_package)

```
git clone --branch v0.7.0 https://github.com/ramasuke/AutoSerial.git
cmake -S AutoSerial -B AutoSerial/build -DCMAKE_BUILD_TYPE=Release -DAUTO_SERIAL_BUILD_TESTS=OFF
cmake --build AutoSerial/build
cmake --install AutoSerial/build --prefix <入れる先>
```

```cmake
find_package(AutoSerial REQUIRED)

add_executable(game main.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
```

自分のプロジェクトの構成で `-DCMAKE_PREFIX_PATH=<入れる先>` を渡します。

### vcpkg

port はこのリポジトリの [packaging/vcpkg/ports](packaging/vcpkg/ports) にあります。vcpkg の本家に入るまでは、overlay port として使います。

```
git clone https://github.com/ramasuke/AutoSerial.git
vcpkg install autoserial --overlay-ports=AutoSerial/packaging/vcpkg/ports
```

そのあとは、vcpkg の toolchain ファイルを渡して、上と同じ `find_package(AutoSerial REQUIRED)` を使います。

### Conan

recipe はこのリポジトリの [packaging/conan](packaging/conan) にあります。Conan Center に入るまでは、recipe からパッケージを作ります。

```
git clone https://github.com/ramasuke/AutoSerial.git
conan create AutoSerial/packaging/conan/all --version 0.7.0 -s compiler.cppstd=20
```

そのあとは、自分のプロジェクトの requires に `autoserial/0.7.0` を足して、上と同じ `find_package(AutoSerial REQUIRED)` を使います。

## 印の書き方

| 印 | 書く場所 | 意味 |
|---|---|---|
| `AUTO_SERIAL_CLASS(Type)` | `struct`・`class` の中 | この型をシリアライズする |
| `AUTO_SERIAL_SKIP` | メンバーの前 | このメンバーは書かない |

```cpp
template <typename T>
class Slot
{
	AUTO_SERIAL_CLASS(Slot)

	T value_{};
	AUTO_SERIAL_SKIP void* cache_ = nullptr;
};
```

印は `auto_serial/marker.h` にあります。

`AUTO_SERIAL_CLASS(Type)` は、friend の宣言を 2 つと、ライブラリだけが呼べるコンストラクタを 1 つ足します。ライブラリは friend で private のメンバーを読み、そのコンストラクタで読み込む先の値を作ります。なので `Read` に既定のコンストラクタは要りません。

マクロがコンストラクタを宣言するので、その型は集成体ではなくなり、暗黙の既定のコンストラクタも無くなります。

- 使うコンストラクタは自分で書きます。たとえば `Boss() = default;`。
- 印を付けた型を、別の印を付けた型のメンバーや基底クラスにするときは、既定のコンストラクタが要ります。`std::vector`・`std::optional`・`std::variant`・`std::map` などの要素にするだけなら要りません。

`AUTO_SERIAL_SKIP` は、コンパイラから見ると何もありません。

できるファイル:

- `x.auto_serial.h` は `x.h` の隣にできます。`Write` や `Read` を呼ぶところで include します。いつでも作り直せるので、コミットしなくてかまいません。
- `x.poly.auto_serial.h` は、`x.h` に派生クラスのある型があるときだけ、同じ場所にできます。派生クラスの一覧が入っていて、派生クラスのヘッダーも読みます。
- `Evolving` と JSON は、メンバーを名前で見分けます。足したメンバーは既定の値のままになり、消したメンバーのデータは飛ばします。名前を変えたメンバーは、1 つ消して 1 つ足したものとして扱います。消したメンバーと同じ名前のメンバーをあとで足すと、前のデータにあるその名前の値を読みます。
- `Evolving` は、名前に加えて型も見ます。型を変えたメンバーは、1 つ消して 1 つ足したものとして扱い、前の値は読みません。エラーにもなりません。同じ値として読める型は同じ型として扱います。たとえば整数は符号の有無だけを見るので、`int` を `std::int64_t` に広げても前の値を読めます。`std::vector<int>` と `std::array<int, 4>`、`std::optional<T>` と仮想関数のない `std::unique_ptr<T>` も同じです。クラスと `std::variant` は中身を見ません。JSON は型を見ず、合わない値は `kTypeMismatch` になります。
- 基底クラスも名前で見分けます。基底クラスを並び替えても、足し引きしても、その前に書いたデータを読めます。型名を変えた基底クラスは、1 つ消して 1 つ足したものとして扱います。
- `Evolving` のデータには、メンバーと型の名前が入ります。0.7 より前の版で書いた `Evolving` のデータは読めません。`auto_serial.lock` は使わなくなったので、消してかまいません。
- JSON では、基底クラスはその名前のキーの下の、別のオブジェクトに入ります。たとえば `{"Enemy":{"name":"Golem"},"hp_":42}`。派生クラスのメンバーは、基底クラスのメンバーと同じ名前でもかまいません。0.5 より前の版で書いた JSON は、基底クラスのメンバーを読めず、初期値のままになります。

### 基底クラスのポインタ

`std::unique_ptr<T>` は、`T` に仮想関数があれば、指している実際の型で書きます。`Evolving` と JSON は型の名前を、`Fixed` は派生クラスの一覧の中の順番を付けます。JSON ではたとえば `{"type":"game::Boss","value":{...}}`。`T` に仮想関数がなければ `T` のまま書き、形は `std::optional<T>` と同じです。空のポインタも読み書きできます。

- 派生クラスのある `T` には、仮想デストラクタと `x.poly.auto_serial.h` の include が要ります。どちらかがなければコンパイルエラーになります。
- 一覧に入るのは、`auto_serial_gen` が 1 回に読むヘッダーの中の、`AUTO_SERIAL_CLASS` を書いた派生クラスです。孫も入ります。クラステンプレート、`.cc` の中の型、`using` の別名を通して継承した型は入りません。
- 一覧にない型を書くときと、知らない型を読むときは、`kUnknownType` のエラーになります。基底クラスの部分だけを書くことはありません。
- 派生クラスを足しても、前の `Evolving` のデータを読めます。型の名前を変えると別の型になり、前のデータにあるその型は読めません。
- 仮想関数のなかった型に仮想関数を足すと、データの形が変わり、その型のポインタの前のデータは読めません。
- RTTI が要ります (MSVC では `/GR`。既定で有効)。
- `std::shared_ptr` は使えません。

### 値を 1 つ包む型

`Meter` や `UserId` のように値を 1 つ包む型は、`auto_serial::Wrapper` を特殊化すると、中の値として読み書きできます。`AUTO_SERIAL_CLASS` は書きません。

```cpp
// meter.h
class Meter
{
public:
	explicit Meter(int raw) : raw_(raw) {}
	const int& raw() const { return raw_; }

private:
	int raw_;
};

template <>
struct auto_serial::Wrapper<Meter>
{
	using Inner = int;
	static const Inner& Get(const Meter& meter) { return meter.raw(); }
	static Meter From(Inner inner) { return Meter(inner); }
};
```

特殊化には `Inner` (中の値の型)、`Get` (中の値を出す)、`From` (中の値から作る) を書きます。`Wrapper` は `auto_serial/wrapper.h` にあり、`auto_serial/auto_serial.h` からも読まれます。特殊化は、その型を `Write` や `Read` に渡すところより前に見えるようにします。包む型のヘッダーに書くのが確実です。

- 3 つの書式とも、中の値をそのまま書いたときと同じバイト・同じ JSON になります。`int hp` を `Hp hp` に変えても、前に書いたデータを読めて、`Fixed` の形のハッシュも変わりません。
- `Inner` は、メンバーに使える型なら何でもかまいません。`AUTO_SERIAL_CLASS` を書いた型も使えます。コピーできる型にします。
- `Get` は参照でも値でも返せます。
- 包む型に既定のコンストラクタは要りません。`Read` は `From` で作ります。
- 読むときは、`Get` で今の値を写し、それに読み込んでから `From` で戻します。読むのに失敗したとき、包む型の値は元のままです。
- `std::vector`・`std::optional`・`std::map` のキーなどの要素にも、`Write` に直に渡す値にも使えます。
- 1 つの型に `AUTO_SERIAL_CLASS` と `Wrapper` の特殊化の両方を書くと、コンパイルエラーになります。

同じ作りの型がたくさんあるときは、concept を付けた部分特殊化でまとめて宣言できます。

```cpp
template <MyUnit T>
struct auto_serial::Wrapper<T>
{
	using Inner = typename T::ValueType;
	static Inner Get(const T& unit) { return unit.value(); }
	static T From(Inner inner) { return T(std::move(inner)); }
};
```

包む型をマクロで作っているとき (`MY_UNIT(Hp, int);` の形) は、そのマクロを `AUTO_SERIAL_CLASS` を書いた型の外に書きます。型の外のマクロは `auto_serial_gen` が読み飛ばします。型の中に書くと AS0201 になるので、`--ignore-macro` にマクロの名前を渡します。

## API

すべて `auto_serial/auto_serial.h` の、名前空間 `auto_serial` にあります。

| 関数 | 返すもの |
|---|---|
| `Write<Format>(value)` | `Expected<std::vector<std::byte>>` |
| `Read<T, Format>(bytes)` | `Expected<T>` |
| `ReadInto<Format>(bytes, value)` | `Expected<void>`。すでにある値に読み込む |
| `ToJson(value)` | `Expected<std::string>` |
| `FromJson<T>(text)` | `Expected<T>` |
| `FromJsonInto(text, value)` | `Expected<void>`。JSON にないメンバーは元の値のまま |

| 書式 | 書くもの | 向いている場面 |
|---|---|---|
| `Evolving` (既定) | 名前の表と、メンバーごとの値 | ビルドより長く残るデータ。セーブデータ、設定 |
| `Fixed` | 型の形のハッシュと、値 | 両側が同じビルド。通信、キャッシュ |
| JSON | メンバーの名前と値 | 人が読み書きするデータ |

メンバーに使える型: `bool`、整数、enum、`float`、`double`、`std::string`、`std::optional`、`std::unique_ptr`、`std::variant`、`std::array` と C の配列、`std::pair` と `std::tuple`、`std::vector`・`std::deque`・`std::list`・`std::set`・`std::map` などの入れ物、`AUTO_SERIAL_CLASS` を書いた型、`auto_serial::Wrapper` を特殊化した型 ([値を 1 つ包む型](#値を-1-つ包む型))。

## 読めない書き方

`auto_serial_gen` は、コンパイラを使わずに自分でヘッダーを読みます。`#include` の先は開かず、`#if` は評価しません。型の中の `#if` の行は、生成するヘッダーにそのまま写します。次の書き方はエラーで止まり、メッセージに直し方が出ます。

| 書いたもの | エラー | 直し方 |
|---|---|---|
| 無名の名前空間の中の、印を付けた型 | AS0010 | 名前のある名前空間に移す |
| 印を付けた、明示的な特殊化・部分特殊化 | AS0014 | 元のテンプレートに印を付ける |
| クラステンプレートの中に入れ子にした、印を付けた型 | AS0015 | テンプレートの外に出す |
| 型の中の、別のファイルで定義したマクロ | AS0201 | メンバーを作らないマクロなら `--ignore-macro` に名前を渡す |
| 1 つの宣言を 2 つに割る `#if` | AS0104 | 宣言をまるごと `#if` の中に入れる |
| 型の中の `#if` で使い、あとで定義し直すマクロ | AS0105 | 定義し直さない |
| `int a = b < c, d = e > f;` | AS0202 | メンバーを 1 文に 1 つずつ宣言する |
| 関数ポインタ・参照・`const`・ビットフィールドのメンバー | AS0204, AS0205, AS0206, AS0209 | `AUTO_SERIAL_SKIP` を付ける |
| 無名の `struct`・`union` のメンバー | AS0207 | 型に名前を付ける |
| `struct { ... } a;`・`enum { ... } b;` | AS0208 | 先に型を定義してから、メンバーを宣言する |
| 基底クラスと同じ名前のメンバー | AS0210 | 名前を変えるか、`AUTO_SERIAL_SKIP` を付ける |

## エラー

### `auto_serial_gen` のエラー

コンパイラと同じ書式なので、IDE からその行に飛べます: `boss.h(12,3): error AS0205: ...`

| 番号 | メッセージ |
|---|---|
| AS0001 | unterminated literal / unterminated raw string literal |
| AS0002 | unterminated comment |
| AS0010 | '*型*' is in an anonymous namespace; it cannot be named from the generated header |
| AS0014 | explicit or partial specializations cannot be marked |
| AS0015 | '*型*' is nested in a class template, which is not supported |
| AS0101 | malformed #*ディレクティブ* |
| AS0102 | unterminated argument list for macro '*マクロ*' |
| AS0103 | macro '*マクロ*' expects *N* arguments, got *M* |
| AS0104 | #*ディレクティブ* splits a declaration inside '*型*' |
| AS0105 | '*マクロ*' is used in #if inside a serialized type and is redefined after it |
| AS0106 | #endif without #if inside the type / unbalanced #if inside '*型*' |
| AS0200 | missing ';' after declaration / cannot read this declaration |
| AS0201 | unknown macro '*マクロ*' (use --ignore-macro *マクロ* if it declares no members) |
| AS0202 | cannot tell '<' and '>' in an initializer from template arguments; declare the members separately |
| AS0204 | function pointer members are not supported; mark it AUTO_SERIAL_SKIP |
| AS0205 | reference member '*メンバー*' cannot be read into; mark it AUTO_SERIAL_SKIP |
| AS0206 | const member '*メンバー*' cannot be read into; mark it AUTO_SERIAL_SKIP |
| AS0207 | anonymous struct and union members are not supported |
| AS0208 | declare members of a type defined in place separately |
| AS0209 | bit-field '*メンバー*' cannot be bound to a reference; mark it AUTO_SERIAL_SKIP |
| AS0210 | member '*メンバー*' has the same name as a base class; rename it or mark it AUTO_SERIAL_SKIP |
| AS0400 | no such file or directory / cannot read the file |
| AS0401 | cannot write the file |

### ライブラリのエラー

失敗した呼び出しは `Error` を返します。中身は `code`、`path` (起きた場所。`bosses[2].hp_` の形)、`detail` です。`ToString(error)` で 1 行にまとまります。

| `ErrorCode` | 意味 |
|---|---|
| `kUnexpectedEnd` | データが途中で終わっている |
| `kTrailingData` | 読み終わったあとにデータが残っている |
| `kShapeMismatch` | `Fixed`: 書いたときと型が違う |
| `kTypeMismatch` | JSON: データがメンバーの型と合わない。`Evolving`: 壊れたデータ (値の種類がメンバーの型と合わない) |
| `kBadLength` | 長さや要素の数がおかしい |
| `kBadValue` | 値がメンバーの型に入らない (範囲の外、0 と 1 以外の `bool`) |
| `kUnknownType` | `std::unique_ptr` の指す先の型が、派生クラスの一覧にない |
| `kSyntax` | JSON の書き方が正しくない |
| `kNotRepresentable` | その書式では表せない値 (JSON の NaN) |

## 仕組み

- **メンバーの一覧を保守しなくてよい。** ツールがヘッダーを読み、隣に `x.auto_serial.h` を書きます。
- **古いデータを読める。** メンバーを名前で見分けるので、メンバーを足し引きしても、その前に書いたデータを読めます。番号を残すファイルは要りません。
- **書式は 3 つ。** `Evolving` (既定。名前つき)、`Fixed` (値だけ。いちばん小さい)、JSON。
- **例外を投げない。** どの関数も `Expected<T>` を返します。C++23 では `std::expected` です。
- **依存がない。** ライブラリはヘッダーだけで、ツールは標準ライブラリだけで動きます。libclang は要りません。

## 動く環境

- C++20。C++23 では `Expected` が `std::expected` になります。
- CMake の入口には CMake 3.20 以上。
- MSVC (Visual Studio 2022)・GCC 14・Clang 18 で、Windows と Linux をテストしています。

## ライセンス

[MIT](LICENSE)
