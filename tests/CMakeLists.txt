include(FetchContent)
FetchContent_Declare(googletest
	URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(auto_serial_tests
	expected_test.cc
	fixed_test.cc
	evolving_test.cc
	json_test.cc
	private_test.cc
	private_other.cc
	initializer_count_test.cc)
target_link_libraries(auto_serial_tests PRIVATE auto_serial::auto_serial GTest::gtest_main)
if(MSVC)
	target_compile_options(auto_serial_tests PRIVATE /W4 /WX /utf-8 /permissive-)
else()
	target_compile_options(auto_serial_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

include(GoogleTest)
gtest_discover_tests(auto_serial_tests)
