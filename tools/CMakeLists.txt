add_library(auto_serial_gen_lib STATIC
	auto_serial_gen/files.cc
	auto_serial_gen/generator.cc
	auto_serial_gen/lexer.cc
	auto_serial_gen/lock.cc
	auto_serial_gen/options.cc
	auto_serial_gen/parser.cc
	auto_serial_gen/preprocessor.cc
	auto_serial_gen/run.cc)
target_include_directories(auto_serial_gen_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(auto_serial_gen_lib PUBLIC cxx_std_20)

add_executable(auto_serial_gen auto_serial_gen/main.cc)
target_link_libraries(auto_serial_gen PRIVATE auto_serial_gen_lib)

foreach(target auto_serial_gen_lib auto_serial_gen)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /WX /utf-8 /permissive-)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
	endif()
endforeach()
