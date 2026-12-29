include(FetchContent)
FetchContent_Declare(googletest
	URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# 手で書かず、auto_serial_gen で game.h から作る。
set(generated_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(
	OUTPUT ${generated_dir}/game.auto_serial.h
	COMMAND auto_serial_gen
		--lock ${CMAKE_CURRENT_SOURCE_DIR}/auto_serial.lock
		--output-dir ${generated_dir}
		${CMAKE_CURRENT_SOURCE_DIR}/game.h
	DEPENDS auto_serial_gen game.h auto_serial.lock
	VERBATIM)

# 派生クラスが別のヘッダーにある型。
add_custom_command(
	OUTPUT
		${generated_dir}/actor.auto_serial.h
		${generated_dir}/actor.poly.auto_serial.h
		${generated_dir}/monster.auto_serial.h
		${generated_dir}/monster.poly.auto_serial.h
	COMMAND auto_serial_gen
		--lock ${CMAKE_CURRENT_SOURCE_DIR}/actor.lock
		--output-dir ${generated_dir}
		${CMAKE_CURRENT_SOURCE_DIR}/actor.h
		${CMAKE_CURRENT_SOURCE_DIR}/monster.h
	DEPENDS auto_serial_gen actor.h monster.h actor.lock
	VERBATIM)

add_executable(auto_serial_tests
	${generated_dir}/game.auto_serial.h
	${generated_dir}/actor.poly.auto_serial.h
	expected_test.cc
	fixed_test.cc
	evolving_test.cc
	json_test.cc
	pointer_test.cc
	private_test.cc
	private_other.cc
	wrapper_test.cc)
target_include_directories(auto_serial_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${generated_dir})
target_link_libraries(auto_serial_tests PRIVATE auto_serial::auto_serial GTest::gtest_main)
add_executable(auto_serial_gen_tests
	gen/lexer_test.cc
	gen/preprocessor_test.cc
	gen/parser_test.cc
	gen/generator_test.cc
	gen/hierarchy_test.cc
	gen/lock_test.cc
	gen/options_test.cc
	gen/files_test.cc)
target_link_libraries(auto_serial_gen_tests PRIVATE auto_serial_gen_lib GTest::gtest_main)

# 生成は上の add_custom_command で行う。リンクの行での生成は使わない。
set_target_properties(auto_serial_tests PROPERTIES AUTO_SERIAL_GENERATE OFF)

foreach(target auto_serial_tests auto_serial_gen_tests)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /WX /utf-8 /permissive-)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
	endif()
endforeach()

include(GoogleTest)
gtest_discover_tests(auto_serial_tests)
gtest_discover_tests(auto_serial_gen_tests)

add_test(NAME readme_tables
	COMMAND ${CMAKE_COMMAND} -DREPO=${PROJECT_SOURCE_DIR}
		-P ${CMAKE_CURRENT_SOURCE_DIR}/readme/check_tables.cmake)

add_test(NAME auto_serial_gen_version COMMAND auto_serial_gen --version)
set_tests_properties(auto_serial_gen_version PROPERTIES
	PASS_REGULAR_EXPRESSION "^auto_serial_gen ${PROJECT_VERSION}[\r\n]+$")

# NuGet のパッケージを、VS が書き足すのと同じ Import を持つ vcxproj で
# 復元・ビルド・実行する。
if(AUTO_SERIAL_BUILD_NUGET AND WIN32)
	find_program(AUTO_SERIAL_MSBUILD msbuild REQUIRED
		HINTS "C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin")
	add_test(NAME msbuild_nuget_sample
		COMMAND ${CMAKE_COMMAND}
			-DMSBUILD=${AUTO_SERIAL_MSBUILD}
			-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/msbuild
			-DWORK=${CMAKE_CURRENT_BINARY_DIR}/msbuild_test
			-DFEED=${AUTO_SERIAL_NUGET_FEED}
			-DVERSION=${PROJECT_VERSION}
			-P ${CMAKE_CURRENT_SOURCE_DIR}/msbuild/run_sample.cmake)
endif()

# リンクの行だけを書いたプロジェクトが、FetchContent と find_package の
# どちらからでも生成・ビルドできる。
foreach(mode fetch find)
	add_test(NAME cmake_consumer_${mode}
		COMMAND ${CMAKE_COMMAND}
			-DMODE=${mode}
			-DREPO=${PROJECT_SOURCE_DIR}
			-DSAMPLE=${CMAKE_CURRENT_SOURCE_DIR}/msbuild
			-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cmake_consumer
			-DGENERATOR=${CMAKE_GENERATOR}
			-DCOMPILER=${CMAKE_CXX_COMPILER}
			"-DFLAGS=${CMAKE_CXX_FLAGS}"
			-P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/run_consumer.cmake)
endforeach()
