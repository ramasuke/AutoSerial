cmake_minimum_required(VERSION 3.20)
project(game CXX)

find_package(AutoSerial REQUIRED)

add_executable(game main.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
