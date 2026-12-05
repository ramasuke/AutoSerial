# SPDX-License-Identifier: MIT
# auto_serial::auto_serial をリンクしたターゲットに、生成のステップを足す。
#
# 使う側は target_link_libraries の 1 行だけ書く。構成の最後に、
# リンクしているターゲットを探し、ビルドの前にそのソースのフォルダを
# auto_serial_gen で読むターゲットを足す。生成物はヘッダーの隣に、
# 番号は <ソースのフォルダ>/auto_serial.lock にできる。
#
# ターゲットのプロパティで変えられる:
#   AUTO_SERIAL_GENERATE       OFF で生成しない
#   AUTO_SERIAL_LOCK_FILE      lock の場所
#   AUTO_SERIAL_IGNORE_MACROS  メンバーを作らないマクロの名前のリスト
include_guard(GLOBAL)

# ツールのターゲットを作らない入口 (Conan の CMakeDeps) では、入れた先の bin から
# exe を探してターゲットにする。このファイルは <prefix>/lib/cmake/AutoSerial にある。
if(NOT TARGET auto_serial::auto_serial_gen)
	find_program(AUTO_SERIAL_GEN_EXECUTABLE auto_serial_gen
		HINTS "${CMAKE_CURRENT_LIST_DIR}/../../../bin"
		DOC "Path to auto_serial_gen"
		REQUIRED)
	add_executable(auto_serial::auto_serial_gen IMPORTED GLOBAL)
	set_target_properties(auto_serial::auto_serial_gen PROPERTIES
		IMPORTED_LOCATION "${AUTO_SERIAL_GEN_EXECUTABLE}")
endif()

function(_auto_serial_collect_targets directory out)
	get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
	get_property(children DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
	foreach(child IN LISTS children)
		_auto_serial_collect_targets("${child}" child_targets)
		list(APPEND targets ${child_targets})
	endforeach()
	set(${out} ${targets} PARENT_SCOPE)
endfunction()

function(_auto_serial_links_library target out)
	set(${out} FALSE PARENT_SCOPE)
	get_target_property(libraries ${target} LINK_LIBRARIES)
	if(NOT libraries)
		return()
	endif()
	foreach(library IN LISTS libraries)
		# PRIVATE などのキーワードや $<LINK_ONLY:...> の中身も見る。
		if(library MATCHES "(^|[:<>,])auto_serial(::auto_serial)?($|[>,])")
			set(${out} TRUE PARENT_SCOPE)
			return()
		endif()
	endforeach()
endfunction()

function(_auto_serial_attach)
	_auto_serial_collect_targets("${CMAKE_SOURCE_DIR}" targets)
	foreach(target IN LISTS targets)
		get_target_property(type ${target} TYPE)
		if(type STREQUAL "INTERFACE_LIBRARY" OR type STREQUAL "UTILITY")
			continue()
		endif()
		get_target_property(generate ${target} AUTO_SERIAL_GENERATE)
		if(NOT generate STREQUAL "generate-NOTFOUND" AND NOT generate)
			continue()
		endif()
		_auto_serial_links_library(${target} links)
		if(NOT links)
			continue()
		endif()

		get_target_property(source_dir ${target} SOURCE_DIR)
		get_target_property(lock ${target} AUTO_SERIAL_LOCK_FILE)
		if(NOT lock)
			set(lock "${source_dir}/auto_serial.lock")
		endif()
		set(arguments --lock "${lock}")
		get_target_property(macros ${target} AUTO_SERIAL_IGNORE_MACROS)
		if(macros)
			foreach(macro IN LISTS macros)
				list(APPEND arguments --ignore-macro "${macro}")
			endforeach()
		endif()
		# ソースのフォルダの外にあるヘッダーも、ソースに書いてあれば読む。
		get_target_property(sources ${target} SOURCES)
		set(inputs "${source_dir}")
		foreach(source IN LISTS sources)
			if(source MATCHES "\\.(h|hh|hpp|hxx)$" AND NOT source MATCHES "\\$<")
				cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${source_dir}"
					NORMALIZE OUTPUT_VARIABLE absolute)
				cmake_path(IS_PREFIX source_dir "${absolute}" NORMALIZE inside)
				if(NOT inside)
					list(APPEND inputs "${absolute}")
				endif()
			endif()
		endforeach()

		# どのヘッダーが変わったかは auto_serial_gen が見て、変わらなければ書かない。
		add_custom_target(${target}_auto_serial
			COMMAND auto_serial::auto_serial_gen ${arguments} ${inputs}
			WORKING_DIRECTORY "${source_dir}"
			COMMENT "auto_serial_gen for ${target}"
			VERBATIM)
		add_dependencies(${target} ${target}_auto_serial)
	endforeach()
endfunction()

get_property(_auto_serial_deferred GLOBAL PROPERTY _AUTO_SERIAL_DEFERRED)
if(NOT _auto_serial_deferred)
	set_property(GLOBAL PROPERTY _AUTO_SERIAL_DEFERRED TRUE)
	cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _auto_serial_attach)
endif()
