@echo off
setlocal
pushd "%~dp0.." || exit /b 1

for %%T in (header_link ccal cmdln cmdsl fs log nj proc scninc thrd) do (
	echo Running test_%%T
	"build\test_%%T.exe"
	if errorlevel 1 goto fail
)

set "test_root=%CD%\build\standalone-tests-%RANDOM%-%RANDOM%"
if exist "%test_root%" (
	echo Integration test directory already exists: "%test_root%" 1>&2
	goto fail
)
echo Integration test files: %test_root%
call tests\profile.bat "%CD%\build\bauma.exe" "%test_root%"
if errorlevel 1 goto fail
popd
exit /b 0

:fail
popd
exit /b 1
