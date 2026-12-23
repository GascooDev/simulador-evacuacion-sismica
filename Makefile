# =====================================================================
#  Makefile — Simulador de Evacuación Sísmica 3D
#  Windows (MSYS2 UCRT64): mingw32-make      Linux: make
#  (también se puede compilar con CMake, ver README.md)
# =====================================================================
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter
SRC      := $(wildcard src/*.cpp)
OBJ      := $(SRC:src/%.cpp=build/%.o)

ifeq ($(OS),Windows_NT)
    EXE  := SimuladorSismo.exe
    # -lmingw32 debe ir antes de -lSDL2main (WinMain de SDL2)
    LIBS := -lmingw32 -lfreeglut -lglew32 -lglfw3 -lassimp -lSDL2main -lSDL2 \
            -lopengl32 -lglu32 -lgdi32 -lwinmm
else
    EXE  := SimuladorSismo
    LIBS := -lglut -lGLEW -lglfw -lassimp -lSDL2 -lGL -lGLU -lpthread
endif

all: $(EXE)

$(EXE): $(OBJ)
	$(CXX) -o $@ $^ $(LIBS)

build/%.o: src/%.cpp $(wildcard src/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -Isrc -c $< -o $@

pruebas: $(EXE)
	./$(EXE) --test-colisiones

galeria: $(EXE)
	./$(EXE) --galeria

clean:
	rm -rf build $(EXE)

.PHONY: all clean pruebas galeria
