cmake_minimum_required(VERSION 3.20)
project(AutoSerial VERSION 0.2.1 LANGUAGES CXX)

# ヘッダーの版は手で書く。ここの版とずれたまま出さないよう、構成で止める。
file(READ include/auto_serial/version.h version_header)
foreach(part MAJOR MINOR PATCH)
	if(NOT version_header MATCHES "#define AUTO_SERIAL_VERSION_${part} ${PROJECT_VERSION_${part}}[\r\n]")
		message(FATAL_ERROR "include/auto_serial/version.h does not match the project version ${PROJECT_VERSION}")
	endif()
endforeach()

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

# リンクの行だけで生成が走るようにする (FetchContent・add_subdirectory の入口)。
if(TARGET auto_serial_gen)
	include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/AutoSerialGenerate.cmake)
endif()

# find_package の入口。
option(AUTO_SERIAL_INSTALL "Generate the install rules" ${PROJECT_IS_TOP_LEVEL})
if(AUTO_SERIAL_INSTALL AND TARGET auto_serial_gen)
	include(GNUInstallDirs)
	include(CMakePackageConfigHelpers)
	set(config_dir ${CMAKE_INSTALL_LIBDIR}/cmake/AutoSerial)
	install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
	install(TARGETS auto_serial auto_serial_gen EXPORT AutoSerialTargets
		RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
	install(EXPORT AutoSerialTargets
		NAMESPACE auto_serial::
		DESTINATION ${config_dir})
	configure_package_config_file(cmake/AutoSerialConfig.cmake.in
		${CMAKE_CURRENT_BINARY_DIR}/AutoSerialConfig.cmake
		INSTALL_DESTINATION ${config_dir})
	write_basic_package_version_file(
		${CMAKE_CURRENT_BINARY_DIR}/AutoSerialConfigVersion.cmake
		COMPATIBILITY SameMinorVersion)
	install(FILES
		${CMAKE_CURRENT_BINARY_DIR}/AutoSerialConfig.cmake
		${CMAKE_CURRENT_BINARY_DIR}/AutoSerialConfigVersion.cmake
		cmake/AutoSerialGenerate.cmake
		DESTINATION ${config_dir})
	install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/AutoSerial)
endif()

if(AUTO_SERIAL_BUILD_NUGET AND WIN32)
	add_subdirectory(packaging)
endif()

if(AUTO_SERIAL_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
