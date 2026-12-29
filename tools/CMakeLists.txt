set(auto_serial_gen_sources
	auto_serial_gen/files.cc
	auto_serial_gen/generator.cc
	auto_serial_gen/hierarchy.cc
	auto_serial_gen/lexer.cc
	auto_serial_gen/lock.cc
	auto_serial_gen/options.cc
	auto_serial_gen/parser.cc
	auto_serial_gen/preprocessor.cc
	auto_serial_gen/run.cc)

# テストから使う。
if(AUTO_SERIAL_BUILD_TESTS)
	add_library(auto_serial_gen_lib STATIC ${auto_serial_gen_sources})
	target_include_directories(auto_serial_gen_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_features(auto_serial_gen_lib PUBLIC cxx_std_20)
endif()

# 配る exe。VC の再頒布パッケージが無い PC でも動くよう、CRT を静的にリンクする。
# テスト (gtest は CRT が DLL) と混ぜないため、ライブラリを使わずにソースから作る。
add_executable(auto_serial_gen auto_serial_gen/main.cc ${auto_serial_gen_sources})
add_executable(auto_serial::auto_serial_gen ALIAS auto_serial_gen)
target_include_directories(auto_serial_gen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(auto_serial_gen PRIVATE cxx_std_20)
set_property(SOURCE auto_serial_gen/main.cc PROPERTY
	COMPILE_DEFINITIONS AUTO_SERIAL_GEN_VERSION="${PROJECT_VERSION}")
set_property(TARGET auto_serial_gen PROPERTY
	MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(WIN32)
	# 引数・パス・出力を UTF-8 で扱う (日本語のフォルダでも壊れない)。
	target_sources(auto_serial_gen PRIVATE auto_serial_gen/auto_serial_gen.manifest)
endif()

foreach(target auto_serial_gen_lib auto_serial_gen)
	if(NOT TARGET ${target})
		continue()
	endif()
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /WX /utf-8 /permissive-)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
	endif()
endforeach()
