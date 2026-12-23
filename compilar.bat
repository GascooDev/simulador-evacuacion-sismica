@echo off
REM =====================================================================
REM  Compilacion en Windows con MinGW-w64 (MSYS2 / UCRT64 o MINGW64)
REM  Ejecutar desde la carpeta del proyecto:   compilar.bat
REM =====================================================================
g++ -std=c++17 -O2 -Wall -Isrc src\*.cpp -o SimuladorSismo.exe ^
  -lmingw32 -lfreeglut -lglew32 -lglfw3 -lassimp -lSDL2main -lSDL2 ^
  -lopengl32 -lglu32 -lgdi32 -lwinmm
if errorlevel 1 (
  echo.
  echo *** Error de compilacion. Revisa que las librerias esten instaladas (ver README.md)
  pause
  exit /b 1
)
echo.
echo Listo: SimuladorSismo.exe
echo Pruebas del motor fisico:  SimuladorSismo.exe --test-colisiones
