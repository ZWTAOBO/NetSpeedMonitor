@echo off
setlocal
cd /d "%~dp0"

set VC_DIR=C:\Program Files\Microsoft Visual Studio\18\Community\VC
set SDK_BIN=C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64
set MSVC_BIN=%VC_DIR%\Tools\MSVC\14.51.36231\bin\Hostx64\x64

echo === Setting up environment ===
call "%VC_DIR%\Auxiliary\Build\vcvarsall.bat" x64

echo.
echo === Compiling resources ===
rc /nologo /fo NetSpeedMonitor.res NetSpeedMonitor.rc
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Compiling C++ files ===
cl /nologo /O2 /MT /W3 /utf-8 /EHsc /std:c++20 /DUNICODE /D_UNICODE ^
    main.cpp FloatingWindow.cpp NetworkMonitor.cpp Settings.cpp SystemMonitor.cpp ^
    NetSpeedMonitor.res ^
    /Fe:NetSpeedMonitor.exe ^
    /link user32.lib gdi32.lib shell32.lib comctl32.lib iphlpapi.lib advapi32.lib ws2_32.lib winhttp.lib /MANIFEST:NO
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Compiling SpeedTest.exe ===
cl /nologo /O2 /MT /W3 /utf-8 /EHsc /std:c++20 /DUNICODE /D_UNICODE ^
    SpeedTest.cpp ^
    /Fe:SpeedTest.exe ^
    /link user32.lib gdi32.lib winhttp.lib /MANIFEST:NO
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo.
echo === Build complete ===
echo Output: NetSpeedMonitor.exe
echo.
