@echo off
setlocal
set "bauma=%~1"
set "root=%~2"
set "HOME=%root%\home"
set "project=%root%\project with spaces"
set "profile=%HOME%\.bauma\dflt_dbg_prfl.nj"
set "release=%HOME%\.bauma\dflt_rlse_prfl.nj"
set "CL="
mkdir "%HOME%" "%project%\src\sample"
if errorlevel 1 exit /b 1
"%bauma%" profile --help >"%root%\help.out"
if errorlevel 1 exit /b 1
findstr /c:"detect" "%root%\help.out" >nul
if errorlevel 1 exit /b 1
"%bauma%" profile detect
if errorlevel 1 exit /b 1
if not exist "%profile%" exit /b 1
if not exist "%release%" exit /b 1
copy /y "%profile%" "%root%\debug.original" >nul
if errorlevel 1 exit /b 1
copy /y "%release%" "%root%\release.original" >nul
if errorlevel 1 exit /b 1
"%bauma%" profile detect >"%root%\detect.out" 2>&1
if not errorlevel 1 (
	echo Detection unexpectedly overwrote profiles. 1>&2
	exit /b 1
)
fc /b "%profile%" "%root%\debug.original" >nul
if errorlevel 1 exit /b 1
fc /b "%release%" "%root%\release.original" >nul
if errorlevel 1 exit /b 1
del "%release%"
if errorlevel 1 exit /b 1
"%bauma%" profile detect >"%root%\detect.out" 2>&1
if not errorlevel 1 exit /b 1
fc /b "%profile%" "%root%\debug.original" >nul
if errorlevel 1 exit /b 1
if exist "%release%" exit /b 1
"%bauma%" profile detect --force
if errorlevel 1 exit /b 1
findstr /c:"rspenc: utf16le" "%profile%" >nul
if errorlevel 1 exit /b 1
>"%project%\src\sample\f.c" echo int f(void) { return 42; }
>"%project%\src\sample\main.cpp" echo extern "C" int f(void); int main() { return f() != 42; }
call :test_mode debug
if errorlevel 1 exit /b 1
copy /y "%release%" "%profile%" >nul
if errorlevel 1 exit /b 1
call :test_mode release
if errorlevel 1 exit /b 1
echo Profile detection tests passed.
exit /b 0

:test_mode
pushd "%project%" || exit /b 1
"%bauma%" >"%root%\build.out" 2>"%root%\build.err"
if errorlevel 1 goto test_fail
set "executable="
for /d %%D in ("build\*-%~1") do if exist "%%D\sample.exe" set "executable=%%D\sample.exe"
if not defined executable goto test_fail
"%executable%"
if errorlevel 1 goto test_fail
"%bauma%" >"%root%\build.out" 2>"%root%\build.err"
if errorlevel 1 goto test_fail
for %%F in ("%root%\build.out") do if not "%%~zF"=="0" goto test_fail
set "BMA_PROFILE_TEST_ENV_CHANGE=1"
"%bauma%" >"%root%\build.out" 2>"%root%\build.err"
if errorlevel 1 goto test_fail
for %%F in ("%root%\build.out") do if not "%%~zF"=="0" goto test_fail
popd
exit /b 0

:test_fail
type "%root%\build.out"
type "%root%\build.err" 1>&2
popd
exit /b 1
