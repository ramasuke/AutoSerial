# NuGet のパッケージ (AutoSerial.<version>.nupkg) を作る。nuget.exe は使わず、
# 中身を並べて zip で固める。出力のフォルダはそのままローカルの置き場になる。
set(stage ${CMAKE_CURRENT_BINARY_DIR}/stage)
set(AUTO_SERIAL_NUGET_FEED ${PROJECT_BINARY_DIR}/nuget CACHE INTERNAL "")
set(nupkg ${AUTO_SERIAL_NUGET_FEED}/AutoSerial.${PROJECT_VERSION}.nupkg)
set(nuget_dir ${CMAKE_CURRENT_SOURCE_DIR}/nuget)

configure_file(${nuget_dir}/AutoSerial.nuspec.in
	${CMAKE_CURRENT_BINARY_DIR}/AutoSerial.nuspec @ONLY)
file(GLOB_RECURSE headers CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/include/*.h)

add_custom_command(
	OUTPUT ${nupkg}
	COMMAND ${CMAKE_COMMAND} -E rm -rf ${stage}
	COMMAND ${CMAKE_COMMAND} -E make_directory
		${stage}/build/native ${stage}/tools ${stage}/_rels ${AUTO_SERIAL_NUGET_FEED}
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/include ${stage}/include
	COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/AutoSerial.nuspec ${stage}
	COMMAND ${CMAKE_COMMAND} -E copy ${nuget_dir}/[Content_Types].xml ${stage}
	COMMAND ${CMAKE_COMMAND} -E copy ${nuget_dir}/_rels/.rels ${stage}/_rels
	COMMAND ${CMAKE_COMMAND} -E copy ${nuget_dir}/AutoSerial.targets ${stage}/build/native
	COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:auto_serial_gen> ${stage}/tools
	COMMAND ${CMAKE_COMMAND} -E rm -f ${nupkg}
	COMMAND ${CMAKE_COMMAND} -E chdir ${stage}
		${CMAKE_COMMAND} -E tar cf ${nupkg} --format=zip --
		AutoSerial.nuspec [Content_Types].xml _rels build include tools
	DEPENDS
		auto_serial_gen
		${headers}
		${CMAKE_CURRENT_BINARY_DIR}/AutoSerial.nuspec
		${nuget_dir}/AutoSerial.targets
		${nuget_dir}/[Content_Types].xml
		${nuget_dir}/_rels/.rels
	COMMENT "Packing AutoSerial.${PROJECT_VERSION}.nupkg"
	VERBATIM)
add_custom_target(auto_serial_nuget ALL DEPENDS ${nupkg})
