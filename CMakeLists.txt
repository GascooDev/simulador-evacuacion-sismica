# =====================================================================
#  Simulador de Evacuación Sísmica 3D — compilación con CMake
#  Windows (MSYS2 UCRT64):  cmake -S . -B build -G "MinGW Makefiles" && cmake --build build -j
#  Linux:                   cmake -S . -B build && cmake --build build -j
# =====================================================================
cmake_minimum_required(VERSION 3.16)
project(SimuladorSismo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(GLUT REQUIRED)          # freeglut: fuentes del HUD y de los carteles 3D
find_package(assimp REQUIRED)
find_package(SDL2 REQUIRED)

file(GLOB FUENTES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
add_executable(SimuladorSismo ${FUENTES})
target_include_directories(SimuladorSismo PRIVATE ${CMAKE_SOURCE_DIR}/src)

if(MSVC)
    target_compile_options(SimuladorSismo PRIVATE /W3 /utf-8)
else()
    target_compile_options(SimuladorSismo PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# SDL2main define WinMain en Windows; en Linux basta SDL2
if(TARGET SDL2::SDL2main)
    target_link_libraries(SimuladorSismo PRIVATE SDL2::SDL2main)
endif()
if(TARGET SDL2::SDL2)
    target_link_libraries(SimuladorSismo PRIVATE SDL2::SDL2)
else()
    target_include_directories(SimuladorSismo PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(SimuladorSismo PRIVATE ${SDL2_LIBRARIES})
endif()

if(TARGET assimp::assimp)
    target_link_libraries(SimuladorSismo PRIVATE assimp::assimp)
else()
    target_link_libraries(SimuladorSismo PRIVATE ${ASSIMP_LIBRARIES})
endif()

target_link_libraries(SimuladorSismo PRIVATE GLEW::GLEW glfw GLUT::GLUT OpenGL::GL OpenGL::GLU)
if(WIN32)
    target_link_libraries(SimuladorSismo PRIVATE gdi32 winmm)
endif()

# el ejecutable busca la carpeta assets/ junto a él o en el directorio de trabajo
add_custom_command(TARGET SimuladorSismo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "Ejecutar desde la carpeta del proyecto: ./build/SimuladorSismo")

enable_testing()
add_test(NAME pruebas_colision COMMAND SimuladorSismo --test-colisiones
         WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
