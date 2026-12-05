# リンクの行だけを書いたプロジェクトを、生成物も lock もない状態から
# 構成・ビルド・実行する。
#   -DMODE=fetch|find -DREPO -DSAMPLE -DWORK -DGENERATOR -DCOMPILER -DFLAGS
cmake_minimum_required(VERSION 3.20)

set(project "${WORK}/${MODE}")
file(REMOVE_RECURSE "${project}")
file(MAKE_DIRECTORY "${project}")
file(COPY "${SAMPLE}/boss.h" "${SAMPLE}/main.cc" DESTINATION "${project}")
set(AUTO_SERIAL_SOURCE "${REPO}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/${MODE}.cmake.in"
	"${project}/CMakeLists.txt" @ONLY)

function(run name)
	execute_process(COMMAND ${ARGN}
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
	message(STATUS "== ${name}\n${output}")
	if(NOT result EQUAL 0)
		message(FATAL_ERROR "${name} failed")
	endif()
	set(output "${output}" PARENT_SCOPE)
endfunction()

set(configure_options -G "${GENERATOR}" -DCMAKE_BUILD_TYPE=Release)
if(COMPILER)
	list(APPEND configure_options "-DCMAKE_CXX_COMPILER=${COMPILER}"
		"-DCMAKE_CXX_FLAGS=${FLAGS}")
endif()

if(MODE STREQUAL "find")
	# AutoSerial を入れてから、入れた先を探させる。
	set(prefix "${WORK}/${MODE}-prefix")
	file(REMOVE_RECURSE "${prefix}")
	run(install_configure "${CMAKE_COMMAND}" -S "${REPO}" -B "${WORK}/${MODE}-lib"
		${configure_options} -DAUTO_SERIAL_BUILD_TESTS=OFF
		-DCMAKE_INSTALL_PREFIX=${prefix})
	run(install_build "${CMAKE_COMMAND}" --build "${WORK}/${MODE}-lib")
	run(install "${CMAKE_COMMAND}" --install "${WORK}/${MODE}-lib")
	list(APPEND configure_options -DCMAKE_PREFIX_PATH=${prefix})
endif()

run(configure "${CMAKE_COMMAND}" -S "${project}" -B "${project}/build"
	${configure_options})
run(build "${CMAKE_COMMAND}" --build "${project}/build")
foreach(file boss.auto_serial.h auto_serial.lock)
	if(NOT EXISTS "${project}/${file}")
		message(FATAL_ERROR "${file} was not generated")
	endif()
endforeach()

find_program(app NAMES app PATHS "${project}/build" NO_DEFAULT_PATH)
run(app "${app}")

# 2 回目は書き直さない。
run(build_again "${CMAKE_COMMAND}" --build "${project}/build")
string(FIND "${output}" " 0 written" unchanged)
if(unchanged EQUAL -1)
	message(FATAL_ERROR "the second build rewrote the generated header")
endif()
