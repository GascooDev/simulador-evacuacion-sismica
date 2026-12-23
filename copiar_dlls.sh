#!/bin/bash
# Copia junto al .exe las DLL de MSYS2 que necesita (para ejecutarlo fuera de la consola de MSYS2
# o llevarlo a otra PC). Ejecutar en la consola MSYS2 tras compilar:   ./copiar_dlls.sh
ldd SimuladorSismo.exe | grep -iE "mingw64|ucrt64|clang64" | awk '{print $3}' | sort -u | xargs -I{} cp -v {} .
