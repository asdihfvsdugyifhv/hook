@echo off
setlocal

:: Setup MSVC Environment
set "VARS_PATH=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
if exist "%VARS_PATH%" (
    call "%VARS_PATH%" x64
) else (
    echo [!] vcvarsall.bat not found at %VARS_PATH%
)

:: Configuration
set INJECTOR_OUT=HookInjector.exe
set DLL_OUT=Hook.dll
set MSVC_FLAGS=/EHsc /O2 /MT /DUNICODE /D_UNICODE
set LIBS=user32.lib gdi32.lib dwmapi.lib d3d11.lib winmm.lib

:: Library Paths
set IMGUI_DIR=..\imgui-master
set MINHOOK_DIR=..\minhook-master

:: Find JNI
if "%JAVA_HOME%"=="" (
    set "JAVA_HOME=C:\Program Files\Java\jdk1.8.0_202"
)
set JNI_INC=/I"%JAVA_HOME%\include" /I"%JAVA_HOME%\include\win32"

:: Build Injector
echo [+] Building Injector...
set IMGUI_SRCS=%IMGUI_DIR%\imgui*.cpp %IMGUI_DIR%\backends\imgui_impl_win32.cpp %IMGUI_DIR%\backends\imgui_impl_dx11.cpp
cl %MSVC_FLAGS% src\injector\main.cpp %IMGUI_SRCS% /I %IMGUI_DIR% /I %IMGUI_DIR%\backends /I src\shared %LIBS% /Fe:%INJECTOR_OUT% /link /SUBSYSTEM:WINDOWS

:: Build DLL
echo [+] Building DLL...
set MH_SRCS=%MINHOOK_DIR%\src\*.c %MINHOOK_DIR%\src\hde\hde64.c
set DLL_LIBS=user32.lib gdi32.lib "%JAVA_HOME%\lib\jvm.lib" winmm.lib
cl %MSVC_FLAGS% /LD src\dll\dll_main.cpp src\dll\sdk.cpp %MH_SRCS% %JNI_INC% /I %MINHOOK_DIR%\include /I %MINHOOK_DIR%\src /I %MINHOOK_DIR%\src\hde /I src\shared %DLL_LIBS% /Fe:%DLL_OUT%

if %ERRORLEVEL% neq 0 (
    echo [!] Failed to build DLL!
    pause
    exit /b %ERRORLEVEL%
)

pause
