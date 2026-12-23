// =====================================================================
//  Render.h — Módulo 2 (parte gráfica): shaders, mallas y modelos
//  · GLEW: carga de funciones modernas (VBO, shaders GLSL)
//  · Assimp: importación de modelos .obj del mobiliario
//  · Iluminación local de Phong por fragmento (8.2.2)
//  · Contadores de triángulos y draw calls por fotograma (8.2.3 / HE5)
// =====================================================================
#pragma once
#include <GL/glew.h>
#include <string>
#include <vector>
#include "Matematica.h"

struct Malla {
    GLuint vbo = 0;
    int    numVertices = 0;
    bool   conColor = false;
    Vec3   mitadOriginal = Vec3(1, 1, 1);   // tamaño real del modelo (m)
    float  minY = 0;                        // punto más bajo (cargarPartes)
};

struct CajaColor { AABB caja; Vec3 color; };
struct Luz { Vec3 pos; Vec3 color; };
struct ParteModelo { std::string nombre; Malla malla; };

// Guarda el búfer trasero actual como BMP de 24 bits
bool guardarBMP(const std::string& ruta, int ancho, int alto);

enum Patron { P_NINGUNO = 0, P_BALDOSA = 1, P_CESPED = 2, P_FRANJAS = 3, P_CONCRETO = 4, P_MURO = 5, P_PISTA = 6 };

class Renderizador {
public:
    static const int MAX_LUCES = 16;

    bool inicializar();
    int  cargarModelo(const std::string& nombre, const std::string& ruta);   // -1 si falla
    int  modelo(const std::string& nombre) const;
    // Carga un OBJ con varios objetos ("o nombre") sin normalizar (metros reales):
    // una malla por objeto, con el color difuso de cada material.
    bool cargarPartes(const std::string& ruta, std::vector<ParteModelo>& partes);
    const Malla& malla(int id) const { return modelos[id]; }

    Malla crearLote(const std::vector<CajaColor>& cajas, bool omitirBase = false);
    void  dibujarMalla(const Malla& m);
    void  dibujarModelo(int id) { if (id >= 0 && id < (int)modelos.size()) dibujarMalla(modelos[id]); }
    void  dibujarCubo() { dibujarMalla(cubo); }     // cubo unitario [-1,1]³
    void  dibujarCaja(const AABB& c, const Vec3& color);

    void usarShader(bool si);
    void fijarVista(const float* modelview);       // tras gluLookAt (+ traslación del edificio)
    void fijarLuces(const std::vector<Luz>& luces, const Vec3& solDir, const Vec3& solColor, const Vec3& ambiente);
    void emisivo(float e);
    void patron(int p);
    void alfa(float a);
    void brillo(float b);
    void polvo(float p, const Vec3& color);
    void interior(const AABB& bajoTecho, float fraccionSol);

    // contadores del perfilador
    int triangulos = 0, llamadas = 0;
    void reiniciarContadores() { triangulos = 0; llamadas = 0; }
    void contar(int tris) { triangulos += tris; ++llamadas; }

private:
    GLuint programa = 0;
    GLint uInvVista = -1, uNumLuces = -1, uLuzPos = -1, uLuzCol = -1, uSolDir = -1, uSolCol = -1,
          uAmbiente = -1, uEmisivo = -1, uPatron = -1, uAlfa = -1, uBrillo = -1, uPolvo = -1, uColorPolvo = -1,
          uInterior = -1, uSolInterior = -1;
    float vista[16];
    Malla cubo;
    std::vector<Malla> modelos;
    std::vector<std::string> nombres;
    Malla subirMalla(const std::vector<float>& datos, bool conColor);
    GLuint compilar(GLenum tipo, const char* fuente);
};
