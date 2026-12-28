cmake_minimum_required(VERSION 3.16)

project(bauma LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB HEADER_FILES "src/bma/*.h")
foreach(HEADER IN LISTS HEADER_FILES)
	set_source_files_properties(${HEADER} PROPERTIES LANGUAGE C)
	if(CMAKE_C_COMPILER_ID STREQUAL "GNU" OR CMAKE_C_COMPILER_ID MATCHES "Clang")
		set_source_files_properties(${HEADER} PROPERTIES COMPILE_OPTIONS "-x;c")
	elseif(MSVC)
		set_source_files_properties(${HEADER} PROPERTIES COMPILE_OPTIONS "/TC")
	endif()
endforeach()

if(CMAKE_C_COMPILER_ID STREQUAL "GNU" OR CMAKE_C_COMPILER_ID MATCHES "Clang")
	add_compile_options(-Wall -Wextra)
endif()

include_directories(src)

add_executable(test_ccal src/bma/ccal.h)
target_compile_definitions(test_ccal PRIVATE BMA_IMPL BMA_CCAL_TEST)

add_executable(test_cmdln src/bma/cmdln.h)
target_compile_definitions(test_cmdln PRIVATE BMA_IMPL BMA_CMDLN_TEST)

add_executable(test_cmdsl src/bma/cmdsl.h)
target_compile_definitions(test_cmdsl PRIVATE BMA_IMPL BMA_CMDSL_IMPL BMA_CMDSL_TEST)

add_executable(test_fs src/bma/fs.h)
target_compile_definitions(test_fs PRIVATE BMA_IMPL BMA_FS_TEST)

add_executable(test_log src/bma/log.h)
target_compile_definitions(test_log PRIVATE BMA_IMPL BMA_LOG_TEST)

add_executable(test_nj src/bma/nj.h)
target_compile_definitions(test_nj PRIVATE BMA_IMPL BMA_NJ_TEST)

add_executable(test_proc src/bma/proc.h)
target_compile_definitions(test_proc PRIVATE BMA_IMPL BMA_PROC_TEST)

add_executable(test_scninc src/bma/scninc.h)
target_compile_definitions(test_scninc PRIVATE BMA_IMPL BMA_SCNINC_TEST)

add_executable(test_thrd src/bma/thrd.h)
target_compile_definitions(test_thrd PRIVATE BMA_IMPL BMA_THRD_TEST)

add_executable(bauma src/bma/main.c)

add_library(test_header_deps OBJECT tests/header_link.c)
target_compile_definitions(test_header_deps PRIVATE BMA_TEST_DEPENDENCIES BMA_DEF=extern)
add_library(test_header_build OBJECT tests/header_link.c)
target_compile_definitions(test_header_build PRIVATE BMA_TEST_BUILD_IMPL BMA_DEF=extern)
add_library(test_header_profile OBJECT tests/header_link.c)
target_compile_definitions(test_header_profile PRIVATE BMA_TEST_PROFILE_IMPL BMA_DEF=extern)
add_executable(test_header_link tests/header_link.c
	$<TARGET_OBJECTS:test_header_deps>
	$<TARGET_OBJECTS:test_header_build>
	$<TARGET_OBJECTS:test_header_profile>)
target_compile_definitions(test_header_link PRIVATE BMA_DEF=extern)

enable_testing()

add_test(NAME test_header_link COMMAND test_header_link)
add_test(NAME test_ccal COMMAND test_ccal)
add_test(NAME test_cmdln COMMAND test_cmdln)
add_test(NAME test_cmdsl COMMAND test_cmdsl)
add_test(NAME test_fs COMMAND test_fs)
add_test(NAME test_log COMMAND test_log)
add_test(NAME test_nj COMMAND test_nj)
add_test(NAME test_proc COMMAND test_proc)
add_test(NAME test_scninc COMMAND test_scninc)
add_test(NAME test_thrd COMMAND test_thrd)
add_test(NAME test_utils COMMAND test_utils)

if(MSVC OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID STREQUAL "GNU"))
	add_test(NAME test_profile COMMAND ${CMAKE_COMMAND}
		-DBAUMA=$<TARGET_FILE:bauma>
		-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/test-profile
		-DEXE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
		-P ${CMAKE_CURRENT_SOURCE_DIR}/tests/profile.cmake)
endif()

if(UNIX AND (CMAKE_C_COMPILER_ID STREQUAL "GNU" OR CMAKE_C_COMPILER_ID MATCHES "Clang"))
	find_program(BAUMA_TEST_CXX NAMES c++ g++ clang++)
	add_test(NAME test_build COMMAND ${CMAKE_COMMAND}
		-DBAUMA=$<TARGET_FILE:bauma>
		-DCC=${CMAKE_C_COMPILER}
		-DCXX=${BAUMA_TEST_CXX}
		-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/test-build-flow
		-P ${CMAKE_CURRENT_SOURCE_DIR}/tests/build.cmake)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
	(CMAKE_C_COMPILER_ID STREQUAL "GNU" OR CMAKE_C_COMPILER_ID MATCHES "Clang"))
	add_test(NAME test_gnu89_syntax COMMAND ${CMAKE_C_COMPILER}
		-std=gnu89 -I${CMAKE_CURRENT_SOURCE_DIR}/src -fsyntax-only
		${CMAKE_CURRENT_SOURCE_DIR}/src/bma/main.c)

	find_program(BAUMA_TEST_CXX NAMES c++ g++ clang++)
	if(BAUMA_TEST_CXX)
		foreach(STANDARD IN ITEMS c++98 c++17)
			add_test(NAME test_${STANDARD}_syntax COMMAND ${BAUMA_TEST_CXX}
				-std=${STANDARD} -I${CMAKE_CURRENT_SOURCE_DIR}/src -x c++ -fsyntax-only
				${CMAKE_CURRENT_SOURCE_DIR}/src/bma/main.c)
			foreach(HEADER_MODE IN ITEMS client build profile)
				if(HEADER_MODE STREQUAL "build")
					set(HEADER_MODE_DEFINE -DBMA_TEST_BUILD_IMPL)
				elseif(HEADER_MODE STREQUAL "profile")
					set(HEADER_MODE_DEFINE -DBMA_TEST_PROFILE_IMPL)
				else()
					set(HEADER_MODE_DEFINE "")
				endif()
				add_test(NAME test_header_${HEADER_MODE}_${STANDARD}_syntax
					COMMAND ${BAUMA_TEST_CXX} -std=${STANDARD}
					-I${CMAKE_CURRENT_SOURCE_DIR}/src ${HEADER_MODE_DEFINE}
					-x c++ -fsyntax-only ${CMAKE_CURRENT_SOURCE_DIR}/tests/header_link.c)
			endforeach()
		endforeach()
	endif()
endif()
