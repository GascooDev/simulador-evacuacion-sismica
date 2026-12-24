#!/bin/sh
# Compila la versión web (WebAssembly) en build_web/salida.
# Requisitos: MSYS2 UCRT64 con el paquete mingw-w64-ucrt-x86_64-emscripten y los
# datos ya horneados (py -3 herramientas/preparar_web.py).
# Uso: sh herramientas/compilar_web.sh [opciones extra de em++]
cd "$(dirname "$0")/.."
EMDIR=/c/msys64/ucrt64/lib/emscripten
export PATH=$EMDIR:/c/msys64/ucrt64/bin:$PATH
mkdir -p build_web/salida build_web/cache
# configuración propia de Emscripten (la del paquete de MSYS2 no se genera sola)
if [ ! -f build_web/emscripten_config.py ]; then
  cat > build_web/emscripten_config.py <<'CFG'
LLVM_ROOT = 'C:/msys64/ucrt64/opt/emscripten-llvm/bin'
BINARYEN_ROOT = 'C:/msys64/ucrt64'
NODE_JS = 'C:/msys64/ucrt64/bin/node.exe'
CFG
fi
# BINARYEN_CORES=1: wasm-opt se cuelga en Windows si optimiza con varios hilos
export EM_CONFIG="$(pwd -W)/build_web/emscripten_config.py" EM_CACHE="$(pwd -W)/build_web/cache" BINARYEN_CORES=1
em++ -std=c++17 -O2 -DSIN_ASSIMP -Isrc src/*.cpp -sUSE_GLFW=3 -sUSE_SDL=2 -sLEGACY_GL_EMULATION=1 -sGL_UNSAFE_OPTS=0 \
  -sMAX_WEBGL_VERSION=1 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=256MB -sSTACK_SIZE=2MB \
  -sLZ4=1 --shell-file web/shell.html --preload-file build_web/datos/assets@assets "$@" \
  -o build_web/salida/index.html > build_web/compilacion.log 2>&1 < /dev/null
r=$?; grep -E "error" build_web/compilacion.log | head -10
[ $r -eq 0 ] && echo "Versión web lista en build_web/salida (index.html, .js, .wasm, .data)"
exit $r
