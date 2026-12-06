# Visual Studio (NuGet) で使う

NuGet のパッケージ `AutoSerial` をインストールすると、vcxproj に次の 2 つが入ります。

- `include` のパス。`#include "auto_serial/auto_serial.h"` がそのまま通ります。
- コンパイルの前に `auto_serial_gen` を呼ぶステップ。プロジェクトのヘッダー (`ClInclude`) を読み、印の付いた型のあるヘッダーの隣に `x.auto_serial.h` を書きます。

## インストールする

1. プロジェクトを右クリックし、「NuGet パッケージの管理」を開きます。
2. パッケージ ソースが nuget.org になっていることを確かめ、`AutoSerial` を探して「インストール」を押します。
3. vcxproj の最後に `AutoSerial.targets` の `Import` が入ります。

## 自分でパッケージを作る

リポジトリからパッケージを作り、ローカルのフォルダを置き場にすることもできます。

```
cmake --preset package
cmake --build --preset package
```

`build/package/nuget/AutoSerial.<版>.nupkg` ができます。Visual Studio の「ツール > NuGet パッケージ マネージャー > パッケージ マネージャー設定 > パッケージ ソース」で `build/package/nuget` のフォルダを足すと、そこから入れられます。

## 使う

```cpp
// boss.h
#include "auto_serial/marker.h"

struct Boss
{
	AUTO_SERIAL_CLASS(Boss)

	int hp = 0;
	std::string name;
};
```

```cpp
// boss.cc
#include "boss.auto_serial.h"  // boss.h も読む

auto bytes = auto_serial::Write(boss);
auto loaded = auto_serial::Read<Boss>(*bytes);
```

- ヘッダーはプロジェクトに入れておきます (`ClInclude`)。入っていないヘッダーは読みません。
- 最初のビルドで、vcxproj の隣に `auto_serial.lock` ができます。メンバーの番号を残すファイルなので、git にコミットします。
- `x.auto_serial.h` は毎回作り直せるので、git に入れなくてかまいません。
- 読めない書き方は、ヘッダーの行に付いたエラー (`boss.h(12,3): error AS0205: ...`) になり、エラー一覧から飛べます。

## 設定

vcxproj か `Directory.Build.props` の `PropertyGroup` に書きます。

| プロパティ | 既定 | 意味 |
|---|---|---|
| `AutoSerialEnabled` | `true` | `false` で生成を止めます。include のパスは残ります |
| `AutoSerialLockFile` | `$(ProjectDir)auto_serial.lock` | メンバーの番号のファイル |
| `AutoSerialIgnoreMacros` | なし | メンバーを作らないマクロの名前。`;` で区切ります |

## 気をつけること

- ヘッダーも `auto_serial.lock` も変わっていないビルドでは、ツールを呼びません。`x.auto_serial.h` を手で消したときは、リビルドしてください。
- プロジェクトに残っている、実在しないヘッダー (`ClInclude`) はエラー AS0400 になります。
- コマンドラインのビルドと CI では、先に復元を呼びます: `msbuild x.vcxproj -t:Restore -p:RestorePackagesConfig=true`
- ツールの exe は x64 の Windows 用です。
