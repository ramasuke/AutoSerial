cmake_minimum_required(VERSION 3.20)
project(test_package LANGUAGES CXX)

find_package(AutoSerial REQUIRED CONFIG)

add_executable(test_package test_package.cpp)
target_link_libraries(test_package PRIVATE auto_serial::auto_serial)
target_compile_features(test_package PRIVATE cxx_std_20)
# Keep the generated files out of the recipe folder.
set_target_properties(test_package PROPERTIES
    AUTO_SERIAL_LOCK_FILE ${CMAKE_CURRENT_BINARY_DIR}/auto_serial.lock)
