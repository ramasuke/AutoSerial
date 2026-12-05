# NuGet のパッケージを見本の vcxproj に復元し、ビルドして動かす。
# 日本語と空白を含むフォルダで行い、パスの文字コードも確かめる。
#   -DMSBUILD -DSOURCE -DWORK -DFEED -DVERSION
cmake_minimum_required(VERSION 3.20)

set(root "${WORK}/日本語 フォルダ")
set(app "${root}/app")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${app}")
file(COPY "${SOURCE}/boss.h" "${SOURCE}/main.cc" DESTINATION "${app}")
configure_file("${SOURCE}/sample.vcxproj.in" "${app}/sample.vcxproj" @ONLY)
file(WRITE "${app}/packages.config"
"<?xml version=\"1.0\" encoding=\"utf-8\"?>
<packages>
  <package id=\"AutoSerial\" version=\"${VERSION}\" targetFramework=\"native\" />
</packages>
")
file(WRITE "${root}/nuget.config"
"<?xml version=\"1.0\" encoding=\"utf-8\"?>
<configuration>
  <config><add key=\"repositoryPath\" value=\"packages\" /></config>
  <packageSources><clear /><add key=\"local\" value=\"${FEED}\" /></packageSources>
</configuration>
")
# 同じ版を作り直しても古いものを使わないよう、全体のキャッシュも分ける。
set(ENV{NUGET_PACKAGES} "${WORK}/nuget-cache")

set(project "${app}/sample.vcxproj")
set(common -p:Configuration=Debug -p:Platform=x64 -nologo -v:m)

function(run_msbuild name expect_success)
	execute_process(
		COMMAND "${MSBUILD}" "${project}" ${common} ${ARGN}
		WORKING_DIRECTORY "${app}"
		RESULT_VARIABLE result
		OUTPUT_VARIABLE output
		ERROR_VARIABLE output)
	message(STATUS "== ${name}\n${output}")
	if(expect_success AND NOT result EQUAL 0)
		message(FATAL_ERROR "${name}: msbuild failed")
	endif()
	if(NOT expect_success AND result EQUAL 0)
		message(FATAL_ERROR "${name}: msbuild should have failed")
	endif()
	set(output "${output}" PARENT_SCOPE)
endfunction()

function(expect_generator_ran ran)
	string(FIND "${output}" "files scanned" found)
	if(ran AND found EQUAL -1)
		message(FATAL_ERROR "auto_serial_gen should have run")
	endif()
	if(NOT ran AND NOT found EQUAL -1)
		message(FATAL_ERROR "auto_serial_gen should not have run")
	endif()
endfunction()

run_msbuild(restore TRUE -t:Restore -p:RestorePackagesConfig=true)

run_msbuild(build TRUE)
expect_generator_ran(TRUE)
if(NOT EXISTS "${app}/boss.auto_serial.h" OR NOT EXISTS "${app}/auto_serial.lock")
	message(FATAL_ERROR "the generated header or the lock file is missing")
endif()

execute_process(COMMAND "${app}/x64/Debug/sample.exe" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
	message(FATAL_ERROR "sample.exe returned ${result}")
endif()

run_msbuild(unchanged TRUE)
expect_generator_ran(FALSE)

# メンバーを足すと、もう一度生成して lock に番号が増える。
file(READ "${app}/boss.h" header)
string(REPLACE "float time = 0.0f;" "float time = 0.0f;\n\tint wave = 0;"
	header "${header}")
file(WRITE "${app}/boss.h" "${header}")
run_msbuild(member_added TRUE)
expect_generator_ran(TRUE)
file(READ "${app}/auto_serial.lock" lock)
string(FIND "${lock}" "sample::Stage wave 3" found)
if(found EQUAL -1)
	message(FATAL_ERROR "the new member is not in the lock file:\n${lock}")
endif()

# 中間フォルダを絶対パスで指定したプロジェクトでも動く。
run_msbuild(absolute_intdir TRUE "-p:IntDir=${WORK}/obj/")
expect_generator_ran(TRUE)

# 読めない書き方は、ファイルと行つきの MSBuild のエラーになる。
string(REPLACE "int wave = 0;" "int& wave;" header "${header}")
file(WRITE "${app}/boss.h" "${header}")
run_msbuild(unreadable FALSE)
string(REGEX MATCH "boss\\.h\\([0-9]+,[0-9]+\\): error AS0205" found "${output}")
if(NOT found)
	message(FATAL_ERROR "AS0205 was not reported as an MSBuild error")
endif()
# エラーは .targets の行に包まれず、boss.h の行に付く。
string(REGEX MATCH "error : [^\n]*boss\\.h\\(" wrapped "${output}")
if(wrapped)
	message(FATAL_ERROR "the error points at AutoSerial.targets, not at boss.h")
endif()
