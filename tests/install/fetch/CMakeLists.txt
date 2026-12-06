cmake_minimum_required(VERSION 3.20)
project(game CXX)

set(AUTO_SERIAL_TAG v0.2.2 CACHE STRING "The AutoSerial tag to fetch")

include(FetchContent)
FetchContent_Declare(AutoSerial
	GIT_REPOSITORY https://github.com/ramasuke/AutoSerial.git
	GIT_TAG ${AUTO_SERIAL_TAG})
FetchContent_MakeAvailable(AutoSerial)

add_executable(game main.cc)
target_link_libraries(game PRIVATE auto_serial::auto_serial)
