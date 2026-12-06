# 版を上げるときに、番号とハッシュの書いてある場所をまとめて直す。
#
# 手順:
#   1. cmake -DSTEP=version -DVERSION=0.3.0 -P scripts/release.cmake
#      番号を全部書き換え、port と recipe のハッシュを空にする。
#   2. コミットして push し、CI が通るのを待つ。
#   3. タグ v0.3.0 を打って push する。release.yml がリリースを作る。
#   4. cmake -DSTEP=hashes -P scripts/release.cmake
#      タグの tar.gz を取り、port と recipe にハッシュを書く。コミットして push する。
#   5. nuget.org に nupkg を出し、Install の workflow を動かして確かめる。
cmake_minimum_required(VERSION 3.20)

get_filename_component(repo "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(portfile "${repo}/packaging/vcpkg/ports/autoserial/portfile.cmake")
set(conandata "${repo}/packaging/conan/all/conandata.yml")

file(READ "${repo}/CMakeLists.txt" text)
if(NOT text MATCHES "project\\(AutoSerial VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)")
	message(FATAL_ERROR "cannot find the version in CMakeLists.txt")
endif()
set(current "${CMAKE_MATCH_1}")

function(replace_in file pattern replacement)
	file(READ "${file}" text)
	if(NOT text MATCHES "${pattern}")
		message(FATAL_ERROR "${file}: nothing matched ${pattern}")
	endif()
	string(REGEX REPLACE "${pattern}" "${replacement}" changed "${text}")
	file(WRITE "${file}" "${changed}")
endfunction()

if(STEP STREQUAL "version")
	if(NOT VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
		message(FATAL_ERROR "pass -DVERSION=<major>.<minor>.<patch>")
	endif()
	set(major "${CMAKE_MATCH_1}")
	set(minor "${CMAKE_MATCH_2}")
	set(patch "${CMAKE_MATCH_3}")
	if(VERSION STREQUAL current)
		message(FATAL_ERROR "the version is already ${VERSION}")
	endif()
	string(REPLACE "." "\\." current_pattern "${current}")

	# 番号がそのまま書いてあるファイル。
	foreach(file
			CMakeLists.txt
			README.md
			README.ja.md
			docs/cmake.md
			packaging/vcpkg/ports/autoserial/vcpkg.json
			packaging/conan/config.yml
			packaging/conan/all/conandata.yml
			tests/install/fetch/CMakeLists.txt
			.github/workflows/ci.yml
			.github/workflows/install.yml)
		replace_in("${repo}/${file}" "${current_pattern}" "${VERSION}")
	endforeach()

	set(header "${repo}/include/auto_serial/version.h")
	replace_in("${header}" "VERSION_MAJOR [0-9]+" "VERSION_MAJOR ${major}")
	replace_in("${header}" "VERSION_MINOR [0-9]+" "VERSION_MINOR ${minor}")
	replace_in("${header}" "VERSION_PATCH [0-9]+" "VERSION_PATCH ${patch}")

	# タグを打つまで、ハッシュは分からない。
	replace_in("${portfile}" "SHA512 [0-9a-f]+" "SHA512 0")
	string(REPEAT "0" 64 zeros)
	replace_in("${conandata}" "sha256: \"[0-9a-f]+\"" "sha256: \"${zeros}\"")
	message(STATUS "${current} -> ${VERSION}")
elseif(STEP STREQUAL "hashes")
	set(archive "${CMAKE_CURRENT_BINARY_DIR}/AutoSerial-${current}.tar.gz")
	file(DOWNLOAD
		"https://github.com/ramasuke/AutoSerial/archive/refs/tags/v${current}.tar.gz"
		"${archive}" STATUS status)
	list(GET status 0 code)
	if(NOT code EQUAL 0)
		message(FATAL_ERROR "cannot download the v${current} archive: ${status}")
	endif()
	file(SHA512 "${archive}" sha512)
	file(SHA256 "${archive}" sha256)
	file(REMOVE "${archive}")
	replace_in("${portfile}" "SHA512 [0-9a-f]+" "SHA512 ${sha512}")
	replace_in("${conandata}" "sha256: \"[0-9a-f]+\"" "sha256: \"${sha256}\"")
	message(STATUS "wrote the hashes of v${current}")
else()
	message(FATAL_ERROR "pass -DSTEP=version or -DSTEP=hashes")
endif()
