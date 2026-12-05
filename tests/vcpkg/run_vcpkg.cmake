# vcpkg の port を overlay port として入れ、find_package で使うプロジェクトを
# ビルドして動かす。port はタグから取るので、タグを打つ前の木を試せるよう、
# 取るところだけを手元の木に差し替えた写しを使う。
#   -DVCPKG_ROOT -DREPO -DWORK [-DTRIPLET] [-DUSE_TAG=ON で差し替えない]
#   [-DBASELINE=<vcpkg のコミット>: Visual Studio に付いてくる vcpkg で要る]
cmake_minimum_required(VERSION 3.20)

# Windows の CI は区切りが逆向きのパスを渡してくる。
foreach(variable REPO WORK VCPKG_ROOT)
	file(TO_CMAKE_PATH "${${variable}}" ${variable})
endforeach()

set(overlay "${WORK}/overlay")
set(project "${WORK}/project")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${project}")
file(COPY "${REPO}/packaging/vcpkg/ports/autoserial" DESTINATION "${overlay}")
if(NOT USE_TAG)
	file(READ "${overlay}/autoserial/portfile.cmake" portfile)
	string(REGEX REPLACE "vcpkg_from_github\\([^)]*\\)"
		"set(SOURCE_PATH \"${REPO}\")" portfile "${portfile}")
	file(WRITE "${overlay}/autoserial/portfile.cmake" "${portfile}")
endif()

file(COPY "${REPO}/tests/msbuild/boss.h" "${REPO}/tests/msbuild/main.cc"
	DESTINATION "${project}")
configure_file("${REPO}/tests/cmake/find.cmake.in" "${project}/CMakeLists.txt" @ONLY)
set(baseline "")
if(BASELINE)
	set(baseline ", \"builtin-baseline\": \"${BASELINE}\"")
endif()
file(WRITE "${project}/vcpkg.json" "{ \"dependencies\": [\"autoserial\"]${baseline} }\n")

function(run name)
	execute_process(COMMAND ${ARGN}
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
	message(STATUS "== ${name}\n${output}")
	if(NOT result EQUAL 0)
		message(FATAL_ERROR "${name} failed")
	endif()
endfunction()

set(options
	-DCMAKE_BUILD_TYPE=Release
	"-DCMAKE_TOOLCHAIN_FILE=${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
	"-DVCPKG_OVERLAY_PORTS=${overlay}")
if(TRIPLET)
	list(APPEND options "-DVCPKG_TARGET_TRIPLET=${TRIPLET}")
endif()
run(configure "${CMAKE_COMMAND}" -S "${project}" -B "${project}/build" -G Ninja ${options})
run(build "${CMAKE_COMMAND}" --build "${project}/build")
foreach(file boss.auto_serial.h auto_serial.lock)
	if(NOT EXISTS "${project}/${file}")
		message(FATAL_ERROR "${file} was not generated")
	endif()
endforeach()
find_program(app NAMES app PATHS "${project}/build" NO_DEFAULT_PATH)
run(app "${app}")
