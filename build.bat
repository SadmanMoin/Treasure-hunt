@echo off
setlocal
cd /d "%~dp0"
set PATH=C:\Program Files (x86)\CodeBlocks\MinGW\bin;%PATH%
if not exist bin\Debug mkdir bin\Debug
g++ -D_STDCALL_SUPPORTED -o "bin\Debug\Tfind.exe" main.cpp -I"deps\freeglut-mingw-master\include" -L"deps\freeglut-mingw-master\lib" -lfreeglut -lopengl32 -lglu32 -lwinmm -lgdi32
echo EXIT=%ERRORLEVEL%
if %ERRORLEVEL%==0 (
  copy /Y "deps\freeglut-mingw-master\bin\freeglut.dll" "bin\Debug\freeglut.dll"
  echo BUILD OK
) else (
  echo BUILD FAILED
)
