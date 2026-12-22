@echo off
setlocal

set "PATH=C:\Qt\6.8.3\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;%PATH%"
set "APP=%~dp0..\build\mingw-debug\SmartStock.exe"

if exist "%APP%" (
    start "" "%APP%"
) else (
    echo SmartStock.exe was not found. Run scripts\build.bat first.
    exit /b 1
)
