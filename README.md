# AutoSerial

[日本語](README.ja.md)

C++20 serialization without hand-written member lists.

## How to use

### 1. Install

| You use | Do this |
|---|---|
| Visual Studio | Install the NuGet package `AutoSerial` |
| CMake | Add the five lines in [CMake (FetchContent)](#cmake-fetchcontent) |
| vcpkg, Conan | See [Install](#install) |

### 2. Put `AUTO_SERIAL_CLASS` in your type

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

### 3. Build

The build writes `boss.auto_serial.h` next to `boss.h`. You do not run anything by hand.

### 4. Write and read

Include `auto_serial/auto_serial.h` and the generated header.

```cpp
// main.cc
#include "auto_serial/auto_serial.h"
#include "boss.auto_serial.h"

int main()
{
	Stage stage;
	stage.bosses.push_back({100, "first"});
	stage.time = 1.5f;

	// Write: the result holds a std::vector<std::byte>.
	auto bytes = auto_serial::Write(stage);
	if (!bytes)
	{
		return 1;
	}

	// Read it back.
	auto loaded = auto_serial::Read<Stage>(*bytes);
	if (!loaded)
	{
		return 1;
	}
	return loaded->bosses.size() == 1 ? 0 : 1;
}
```

### Things you will want next

Save to a file and load it:

```cpp
auto bytes = auto_serial::Write(stage);
std::ofstream("stage.bin", std::ios::binary)
    .write(reinterpret_cast<const char*>(bytes->data()), bytes->size());

std::ifstream file("stage.bin", std::ios::binary);
std::vector<char> data(std::istreambuf_iterator<char>(file), {});
auto loaded = auto_serial::Read<Stage>(std::as_bytes(std::span(data)));
```

Use JSON:

```cpp
auto json = auto_serial::ToJson(stage);            // holds a std::string
auto loaded = auto_serial::FromJson<Stage>(*json);
```

See why a call failed:

```cpp
auto loaded = auto_serial::Read<Stage>(data);
if (!loaded)
{
	std::cerr << auto_serial::ToString(loaded.error()) << '\n';  // bosses[2].hp: type mismatch
}
```

Leave a member out:

```cpp
struct Boss
{
	AUTO_SERIAL_CLASS(Boss)

	int hp = 0;
	AUTO_SERIAL_SKIP int cached_damage = 0;  // not written
};
```

Use a class with private members. Nothing extra to write:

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

Make the data smaller when both sides are the same build (networking, caches):

```cpp
auto bytes = auto_serial::Write<auto_serial::Fixed>(stage);
auto loaded = auto_serial::Read<Stage, auto_serial::Fixed>(*bytes);
```

Save derived classes through a pointer to the base class:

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

	std::vector<std::unique_ptr<Enemy>> enemies;  // can hold a Boss and so on
};

// main.cc
#include "enemy.poly.auto_serial.h"
#include "stage.auto_serial.h"
```

Mark `Enemy` and its derived classes with `AUTO_SERIAL_CLASS`, and include `enemy.poly.auto_serial.h` where you call `Write` or `Read`. You do not register the derived classes. See [Pointers to base classes](#pointers-to-base-classes) for the details.

Add or remove a member: just edit the struct and build. Data written before the change still loads; a new member keeps its default value.

The rest of this page is reference.

## Install

Pick one. With all of them, generation runs by itself before compilation.

### NuGet (Visual Studio)

Install the package `AutoSerial` from nuget.org: right-click the project, choose **Manage NuGet Packages**, search for `AutoSerial`, and press **Install**.

That adds the include path and a build step that reads the headers in the project (`ClInclude`). The tool in the package is an x64 Windows executable. See [docs/nuget.md](docs/nuget.md) for the settings.

### CMake (FetchContent)

```cmake
include(FetchContent)
FetchContent_Declare(AutoSerial
	GIT_REPOSITORY https://github.com/ramasuke/AutoSerial.git
	GIT_TAG v0.6.0)
FetchContent_MakeAvailable(AutoSerial)

add_executable(game main.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
```

Linking `auto_serial::auto_serial` is all you write. The tool is built from source with your project, and a step that reads the target's source folder is added before the build. See [docs/cmake.md](docs/cmake.md) for the settings.

### CMake (find_package)

```
git clone --branch v0.6.0 https://github.com/ramasuke/AutoSerial.git
cmake -S AutoSerial -B AutoSerial/build -DCMAKE_BUILD_TYPE=Release -DAUTO_SERIAL_BUILD_TESTS=OFF
cmake --build AutoSerial/build
cmake --install AutoSerial/build --prefix <prefix>
```

```cmake
find_package(AutoSerial REQUIRED)

add_executable(game main.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
```

Pass `-DCMAKE_PREFIX_PATH=<prefix>` when you configure your project.

### vcpkg

The port is in this repository, under [packaging/vcpkg/ports](packaging/vcpkg/ports). Until it is in the vcpkg registry, use it as an overlay port:

```
git clone https://github.com/ramasuke/AutoSerial.git
vcpkg install autoserial --overlay-ports=AutoSerial/packaging/vcpkg/ports
```

Then use `find_package(AutoSerial REQUIRED)` as above, with the vcpkg toolchain file.

### Conan

The recipe is in this repository, under [packaging/conan](packaging/conan). Until it is in Conan Center, build the package from the recipe:

```
git clone https://github.com/ramasuke/AutoSerial.git
conan create AutoSerial/packaging/conan/all --version 0.6.0 -s compiler.cppstd=20
```

Then add `autoserial/0.6.0` to the requirements of your project and use `find_package(AutoSerial REQUIRED)` as above.

## Marking types

| Marker | Where | Meaning |
|---|---|---|
| `AUTO_SERIAL_CLASS(Type)` | Inside a `struct` or `class` | Serialize this type |
| `AUTO_SERIAL_SKIP` | Before a member | Do not serialize this member |

```cpp
template <typename T>
class Slot
{
	AUTO_SERIAL_CLASS(Slot)

	T value_{};
	AUTO_SERIAL_SKIP void* cache_ = nullptr;
};
```

The markers are in `auto_serial/marker.h`.

`AUTO_SERIAL_CLASS(Type)` adds two friend declarations and a constructor that only the library can call. The library reads private members through the friends and makes the value to read into with that constructor, so `Read` does not need a default constructor.

Because the macro declares a constructor, the type is no longer an aggregate and has no implicit default constructor:

- Write the constructors you use yourself, for example `Boss() = default;`.
- A marked type that is a member or a base class of another marked type needs a default constructor. Elements of `std::vector`, `std::optional`, `std::variant`, `std::map` and the like do not.

`AUTO_SERIAL_SKIP` expands to nothing for the compiler.

Files:

- `x.auto_serial.h` is written next to `x.h`. Include it where you call `Write` or `Read`. It can be rebuilt at any time, so you do not need to commit it.
- `x.poly.auto_serial.h` is written to the same place, only when a type in `x.h` has derived classes. It holds the list of them and includes their headers.
- `Evolving` and JSON tell members apart by name. A new member keeps its default value, and the data of a removed member is skipped. A renamed member counts as one member removed and one added. If you later add a member with the name of a removed one, it reads the value stored under that name in older data.
- `Evolving` also looks at the type. A member whose type changed counts as one member removed and one added: the old value is not read, and it is not an error. Types that read the same value count as the same type. For example, integers differ only by signedness, so widening `int` to `std::int64_t` still reads the old value. The same holds for `std::vector<int>` and `std::array<int, 4>`, and for `std::optional<T>` and a `std::unique_ptr<T>` to a type without virtual functions. Classes and `std::variant` are not looked into. JSON does not look at the type, and a value that does not fit is `kTypeMismatch`.
- Base classes are told apart by name too. You can reorder, add and remove base classes and still read data written before the change. A base class whose type name changed counts as one removed and one added.
- `Evolving` data holds the names of members and types. `Evolving` data written by versions before 0.7 cannot be read. `auto_serial.lock` is no longer used, so you can delete it.
- JSON puts each base class in its own object under the name of the base class, for example `{"Enemy":{"name":"Golem"},"hp_":42}`. A member of the derived class can have the same name as a member of the base class. In JSON written by versions before 0.5, the members of base classes cannot be read and keep their initial values.

### Pointers to base classes

If `T` has virtual functions, `std::unique_ptr<T>` is written as the actual type it points to. `Evolving` and JSON add the name of the type, and `Fixed` adds its position in the list of derived classes. In JSON, for example, `{"type":"game::Boss","value":{...}}`. If `T` has no virtual functions, it is written as `T`, in the same form as `std::optional<T>`. Null pointers can be written and read.

- A `T` that has derived classes needs a virtual destructor, and you need to include its `x.poly.auto_serial.h`. Without either, the code does not compile.
- The list holds the derived classes marked with `AUTO_SERIAL_CLASS` in the headers that one run of `auto_serial_gen` reads, including classes derived indirectly. It does not hold class templates, types in a `.cc` file, or types that inherit through a `using` alias.
- Writing a type that is not in the list and reading an unknown type both fail with `kUnknownType`. The library never writes only the base class part.
- You can add derived classes and still read older `Evolving` data. A renamed type is a different type, so older data that holds it cannot be read.
- Adding virtual functions to a type that had none changes the form of the data, so older data for pointers to that type cannot be read.
- RTTI is required (`/GR` in MSVC, on by default).
- `std::shared_ptr` is not supported.

### Types that wrap one value

A type that wraps one value, such as `Meter` or `UserId`, is read and written as the value inside once you specialize `auto_serial::Wrapper` for it. Do not mark it with `AUTO_SERIAL_CLASS`.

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

The specialization has `Inner` (the type of the value inside), `Get` (returns the value inside) and `From` (makes the type from the value inside). `Wrapper` is in `auto_serial/wrapper.h`, which `auto_serial/auto_serial.h` also includes. The specialization must be visible before the type is passed to `Write` or `Read`. The header of the wrapping type is the safe place for it.

- In all three formats the bytes and the JSON are the same as for the value inside. You can change `int hp` to `Hp hp` and still read the data written before, and the shape hash of `Fixed` does not change.
- `Inner` can be any type you can use as a member, including a type marked with `AUTO_SERIAL_CLASS`. It must be copyable.
- `Get` can return a reference or a value.
- The wrapping type needs no default constructor. `Read` makes it with `From`.
- Reading copies the current value with `Get`, reads into the copy, and puts it back with `From`. When reading fails, the wrapping value is left as it was.
- It also works as an element of `std::vector`, `std::optional` and others, as a key of `std::map`, and as the value passed straight to `Write`.
- A type with both `AUTO_SERIAL_CLASS` and a specialization of `Wrapper` is a compile error.

When you have many types of the same form, declare them all at once with a partial specialization constrained by a concept.

```cpp
template <MyUnit T>
struct auto_serial::Wrapper<T>
{
	using Inner = typename T::ValueType;
	static Inner Get(const T& unit) { return unit.value(); }
	static T From(Inner inner) { return T(std::move(inner)); }
};
```

When a macro makes the wrapping types (`MY_UNIT(Hp, int);`), write the macro outside the types marked with `AUTO_SERIAL_CLASS`. `auto_serial_gen` skips macros outside a type. Inside a type the macro is reported as AS0201, so pass its name to `--ignore-macro`.

## API

Everything is in `auto_serial/auto_serial.h`, in the namespace `auto_serial`.

| Function | Returns |
|---|---|
| `Write<Format>(value)` | `Expected<std::vector<std::byte>>` |
| `Read<T, Format>(bytes)` | `Expected<T>` |
| `ReadInto<Format>(bytes, value)` | `Expected<void>`. Reads into an existing value |
| `ToJson(value)` | `Expected<std::string>` |
| `FromJson<T>(text)` | `Expected<T>` |
| `FromJsonInto(text, value)` | `Expected<void>`. Members that are not in the JSON keep their values |

| Format | What it writes | Use it when |
|---|---|---|
| `Evolving` (default) | A table of names, then each member's value | The data outlives the build: save files, settings |
| `Fixed` | A hash of the type's shape, then the values | Both sides are the same build: networking, caches |
| JSON | Member names and values | People read or edit the data |

Types you can use as members: `bool`, integers, enums, `float`, `double`, `std::string`, `std::optional`, `std::unique_ptr`, `std::variant`, `std::array` and C arrays, `std::pair` and `std::tuple`, containers such as `std::vector`, `std::deque`, `std::list`, `std::set` and `std::map`, any type marked with `AUTO_SERIAL_CLASS`, and any type with a specialization of `auto_serial::Wrapper` ([Types that wrap one value](#types-that-wrap-one-value)).

## What the tool cannot read

`auto_serial_gen` reads headers by itself, without a compiler. It does not open `#include` files and does not evaluate `#if`; it copies `#if` lines inside a type into the generated header. It stops with an error on the following, and each message says what to write instead.

| What you wrote | Error | What to do |
|---|---|---|
| A marked type in an anonymous namespace | AS0010 | Move it to a named namespace |
| A marked explicit or partial specialization | AS0014 | Mark the primary template |
| A marked type nested in a class template | AS0015 | Move it out of the template |
| A macro in the type that is defined in another file | AS0201 | Name it in `--ignore-macro` if it declares no members |
| `#if` that splits one declaration in two | AS0104 | Put the whole declaration inside the `#if` |
| A macro used in `#if` inside the type and redefined later | AS0105 | Do not redefine it |
| `int a = b < c, d = e > f;` | AS0202 | Declare the members one per statement |
| Function pointer, reference, `const` and bit-field members | AS0204, AS0205, AS0206, AS0209 | Mark them `AUTO_SERIAL_SKIP` |
| Anonymous `struct` and `union` members | AS0207 | Give the type a name |
| `struct { ... } a;` and `enum { ... } b;` | AS0208 | Define the type first, then declare the member |
| A member with the same name as a base class | AS0210 | Rename it, or mark it `AUTO_SERIAL_SKIP` |

## Errors

### From `auto_serial_gen`

The format is the same as the compiler's, so the IDE can jump to the line: `boss.h(12,3): error AS0205: ...`.

| Code | Message |
|---|---|
| AS0001 | unterminated literal / unterminated raw string literal |
| AS0002 | unterminated comment |
| AS0010 | '*type*' is in an anonymous namespace; it cannot be named from the generated header |
| AS0014 | explicit or partial specializations cannot be marked |
| AS0015 | '*type*' is nested in a class template, which is not supported |
| AS0101 | malformed #*directive* |
| AS0102 | unterminated argument list for macro '*macro*' |
| AS0103 | macro '*macro*' expects *N* arguments, got *M* |
| AS0104 | #*directive* splits a declaration inside '*type*' |
| AS0105 | '*macro*' is used in #if inside a serialized type and is redefined after it |
| AS0106 | #endif without #if inside the type / unbalanced #if inside '*type*' |
| AS0200 | missing ';' after declaration / cannot read this declaration |
| AS0201 | unknown macro '*macro*' (use --ignore-macro *macro* if it declares no members) |
| AS0202 | cannot tell '<' and '>' in an initializer from template arguments; declare the members separately |
| AS0204 | function pointer members are not supported; mark it AUTO_SERIAL_SKIP |
| AS0205 | reference member '*member*' cannot be read into; mark it AUTO_SERIAL_SKIP |
| AS0206 | const member '*member*' cannot be read into; mark it AUTO_SERIAL_SKIP |
| AS0207 | anonymous struct and union members are not supported |
| AS0208 | declare members of a type defined in place separately |
| AS0209 | bit-field '*member*' cannot be bound to a reference; mark it AUTO_SERIAL_SKIP |
| AS0210 | member '*member*' has the same name as a base class; rename it or mark it AUTO_SERIAL_SKIP |
| AS0400 | no such file or directory / cannot read the file |
| AS0401 | cannot write the file |

### From the library

A failed call returns an `Error` with `code`, `path` (where it happened, such as `bosses[2].hp_`) and `detail`. `ToString(error)` joins them into one line.

| `ErrorCode` | Meaning |
|---|---|
| `kUnexpectedEnd` | The data ends too early |
| `kTrailingData` | Data is left after the value |
| `kShapeMismatch` | `Fixed`: the type is not the same as when the data was written |
| `kTypeMismatch` | JSON: the data does not fit the type of the member. `Evolving`: broken data (the kind of the value does not fit the type of the member) |
| `kBadLength` | A length or an element count is wrong |
| `kBadValue` | The value does not fit the member (out of range, a `bool` that is not 0 or 1) |
| `kUnknownType` | The type that a `std::unique_ptr` points to is not in the list of derived classes |
| `kSyntax` | The JSON is malformed |
| `kNotRepresentable` | The format cannot hold the value (NaN in JSON) |

## How it works

- **No member lists to maintain.** The tool reads your headers and writes `x.auto_serial.h` next to them.
- **Old data stays readable.** Members are told apart by name, so you can add and remove members and still read data written before the change. There is no file of numbers to keep.
- **Three formats.** `Evolving` (the default, named members), `Fixed` (values only, smallest), and JSON.
- **No exceptions.** Every function returns `Expected<T>`, which is `std::expected` in C++23.
- **No dependencies.** The library is header-only, and the tool uses only the standard library. It does not need libclang.

## Requirements

- C++20. With C++23, `Expected` is `std::expected`.
- CMake 3.20 or later for the CMake entry points.
- Tested with MSVC (Visual Studio 2022), GCC 14 and Clang 18, on Windows and Linux.

## License

[MIT](LICENSE)
