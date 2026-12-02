@echo off
rem Builds and runs the Christmas market with MSYS2 g++ + freeglut (no Visual Studio needed).
set MINGW=D:\work\MSYS2\MSYS2\ucrt64\bin
set PATH=%MINGW%;%PATH%
cd /d "%~dp0"
if not exist mingw\out mkdir mingw\out
echo Building...
g++ -O2 -Wno-unknown-pragmas OpenGL3DTemplate.cpp -I mingw -o mingw\out\ChristmasMarket.exe -static-libgcc -static-libstdc++ -lfreeglut -lopengl32 -lglu32 -lwinmm
if errorlevel 1 (
  echo BUILD FAILED
  pause
  exit /b 1
)
copy /y "%MINGW%\libfreeglut.dll" mingw\out\ >nul
cd mingw\out
start "" ChristmasMarket.exe
