# Conan の recipe でパッケージを作り、test_package をビルドして動かす。
# recipe はタグの tar.gz から取るので、タグを打つ前の木を試せるよう、
# 手元の HEAD を固めたものに向けた写しを使う。
#   -DCONAN=<conan の exe> -DREPO -DWORK -DVERSION [-DUSE_TAG=ON で差し替えない]
cmake_minimum_required(VERSION 3.20)

# Windows の CI は区切りが逆向きのパスを渡してくる。
foreach(variable REPO WORK)
	file(TO_CMAKE_PATH "${${variable}}" ${variable})
endforeach()

set(recipe "${WORK}/recipe")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(COPY "${REPO}/packaging/conan/all/" DESTINATION "${recipe}")

function(run name)
	execute_process(COMMAND ${ARGN}
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
	message(STATUS "== ${name}\n${output}")
	if(NOT result EQUAL 0)
		message(FATAL_ERROR "${name} failed")
	endif()
endfunction()

if(NOT USE_TAG)
	set(archive "${WORK}/source.tar.gz")
	run(archive git -C "${REPO}" archive --format=tar.gz
		--prefix=AutoSerial-${VERSION}/ -o "${archive}" HEAD)
	file(SHA256 "${archive}" hash)
	file(WRITE "${recipe}/conandata.yml"
"sources:
  \"${VERSION}\":
    url: \"file:///${archive}\"
    sha256: \"${hash}\"
")
endif()

# 本人の ~/.conan2 を汚さない。
set(ENV{CONAN_HOME} "${WORK}/home")
run(profile "${CONAN}" profile detect --force)
run(create "${CONAN}" create "${recipe}" --version ${VERSION}
	-s compiler.cppstd=20 --build=missing)
