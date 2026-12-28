@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "run_tests="
if "%~1"=="--test" set "run_tests=1"
if not "%~1"=="" if not "%~1"=="--test" goto usage
if not "%~2"=="" goto usage
where cl.exe >nul 2>nul
if errorlevel 1 (
	echo cl.exe not found. Run this from a Visual Studio Developer Command Prompt. 1>&2
	goto fail
)
if not exist build mkdir build
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /Fo"build\bauma.obj" /Fe"build\bauma.exe" src\bma\main.c
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_CCAL_TEST /Fo"build\test_ccal.obj" /Fe"build\test_ccal.exe" src\bma\ccal.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_CMDLN_TEST /Fo"build\test_cmdln.obj" /Fe"build\test_cmdln.exe" src\bma\cmdln.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_CMDSL_TEST /Fo"build\test_cmdsl.obj" /Fe"build\test_cmdsl.exe" src\bma\cmdsl.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_FS_TEST /Fo"build\test_fs.obj" /Fe"build\test_fs.exe" src\bma\fs.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_LOG_TEST /Fo"build\test_log.obj" /Fe"build\test_log.exe" src\bma\log.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_NJ_TEST /Fo"build\test_nj.obj" /Fe"build\test_nj.exe" src\bma\nj.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_PROC_TEST /Fo"build\test_proc.obj" /Fe"build\test_proc.exe" src\bma\proc.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_SCNINC_TEST /Fo"build\test_scninc.obj" /Fe"build\test_scninc.exe" src\bma\scninc.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /DBMA_IMPL /DBMA_THRD_TEST /Fo"build\test_thrd.obj" /Fe"build\test_thrd.exe" src\bma\thrd.h
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /Isrc /DBMA_DEF=extern /DBMA_TEST_DEPENDENCIES /c tests\header_link.c /Fo"build\header_deps.obj"
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /Isrc /DBMA_DEF=extern /DBMA_TEST_BUILD_IMPL /c tests\header_link.c /Fo"build\header_build.obj"
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /Isrc /DBMA_DEF=extern /DBMA_TEST_PROFILE_IMPL /c tests\header_link.c /Fo"build\header_profile.obj"
if errorlevel 1 goto fail
cl /nologo /W3 /TC /D_CRT_SECURE_NO_WARNINGS /Isrc /DBMA_DEF=extern /Fo"build\header_client.obj" /Fe"build\test_header_link.exe" tests\header_link.c /link build\header_deps.obj build\header_build.obj build\header_profile.obj
if errorlevel 1 goto fail
if defined run_tests (
	call tests\run.bat
	if errorlevel 1 goto fail
)
popd
exit /b 0

:usage
echo Usage: build.bat [--test] 1>&2
:fail
popd
exit /b 1
