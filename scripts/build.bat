@echo off
setlocal

set "CMAKE=C:\Program Files\CMake\bin\cmake.exe"
set "NINJA=C:\Qt\Tools\Ninja\ninja.exe"
set "PATH=C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.3\mingw_64\bin;%PATH%"

"%CMAKE%" --preset mingw-debug
if errorlevel 1 exit /b %errorlevel%

"%CMAKE%" --build --preset mingw-debug
exit /b %errorlevel%
