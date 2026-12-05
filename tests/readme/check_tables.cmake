# README のエラーの表が、ソースとずれていないかを確かめる。
#   cmake -DREPO=<リポジトリ> -P check_tables.cmake
# ツールのエラー番号 (ASxxxx) と、ライブラリの ErrorCode の名前の集まりを比べる。
set(failed FALSE)

# text の中の pattern を全部拾い、重複を消して並べる。
function(collect out text pattern)
	string(REGEX MATCHALL "${pattern}" found "${text}")
	list(REMOVE_DUPLICATES found)
	list(SORT found)
	set(${out} "${found}" PARENT_SCOPE)
endfunction()

set(source_text "")
file(GLOB tool_sources ${REPO}/tools/auto_serial_gen/*.cc)
foreach(file ${tool_sources})
	file(READ ${file} text)
	string(APPEND source_text "${text}")
endforeach()
collect(tool_codes "${source_text}" "\"AS[0-9][0-9][0-9][0-9]\"")
string(REPLACE "\"" "" tool_codes "${tool_codes}")

file(READ ${REPO}/include/auto_serial/error.h error_header)
string(REGEX MATCH "enum class ErrorCode[^}]*}" error_enum "${error_header}")
collect(library_codes "${error_enum}" "k[A-Z][A-Za-z]+")

foreach(readme README.md README.ja.md)
	file(READ ${REPO}/${readme} text)
	# 表の行の先頭の列だけを見る。
	collect(readme_tool "${text}" "\n\\| AS[0-9][0-9][0-9][0-9] \\|")
	string(REGEX REPLACE "[^AS0-9;]" "" readme_tool "${readme_tool}")
	collect(readme_library "${text}" "\n\\| `k[A-Z][A-Za-z]+` \\|")
	string(REGEX REPLACE "[^A-Za-z;]" "" readme_library "${readme_library}")
	if(NOT readme_tool STREQUAL tool_codes)
		message(SEND_ERROR "${readme}: the AS code table is [${readme_tool}], the sources have [${tool_codes}]")
		set(failed TRUE)
	endif()
	if(NOT readme_library STREQUAL library_codes)
		message(SEND_ERROR "${readme}: the ErrorCode table is [${readme_library}], error.h has [${library_codes}]")
		set(failed TRUE)
	endif()
endforeach()

if(NOT failed)
	list(LENGTH tool_codes tool_count)
	list(LENGTH library_codes library_count)
	message(STATUS "README tables match: ${tool_count} AS codes, ${library_count} ErrorCode values")
endif()
