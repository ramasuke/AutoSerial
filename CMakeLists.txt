cmake_minimum_required(VERSION 3.20)
project(AutoSerial VERSION 0.1.1 LANGUAGES CXX)

option(AUTO_SERIAL_BUILD_TESTS "Build the AutoSerial tests" ${PROJECT_IS_TOP_LEVEL})
option(AUTO_SERIAL_BUILD_GENERATOR "Build auto_serial_gen" ON)
option(AUTO_SERIAL_BUILD_NUGET "Build the NuGet package (Windows)" OFF)

add_library(auto_serial INTERFACE)
add_library(auto_serial::auto_serial ALIAS auto_serial)
target_include_directories(auto_serial INTERFACE
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
	$<INSTALL_INTERFACE:include>)
target_compile_features(auto_serial INTERFACE cxx_std_20)

if(AUTO_SERIAL_BUILD_GENERATOR OR AUTO_SERIAL_BUILD_TESTS OR AUTO_SERIAL_BUILD_NUGET)
	add_subdirectory(tools)
endif()

if(AUTO_SERIAL_BUILD_NUGET AND WIN32)
	add_subdirectory(packaging)
endif()

if(AUTO_SERIAL_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
