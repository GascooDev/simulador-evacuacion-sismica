# =====================================================================
#  Makefile — Simulador de Evacuación Sísmica 3D (CGA · Diego Enrique Gasco Ramirez · UNT)
#  Windows (MSYS2/MinGW-w64):  mingw32-make      Linux:  make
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
    MKDIR = if not exist build mkdir build
else
    EXE  := SimuladorSismo
    LIBS := -lglut -lGLEW -lglfw -lassimp -lSDL2 -lGL -lGLU -lpthread
    MKDIR = mkdir -p build
endif

all: $(EXE)

$(EXE): $(OBJ)
	$(CXX) -o $@ $^ $(LIBS)

build/%.o: src/%.cpp src/*.h
	@$(MKDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

pruebas: $(EXE)
	./$(EXE) --test-colisiones

modelos:
	python herramientas/generar_modelos.py

personajes:
	python herramientas/generar_personajes.py

galeria: $(EXE)
	./$(EXE) --galeria

clean:
	rm -rf build $(EXE)

.PHONY: all clean pruebas modelos personajes galeria
