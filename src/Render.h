// =====================================================================
//  Render.h — Módulo 2 (parte gráfica): shaders, mallas y modelos
//  · GLEW: carga de funciones modernas (VBO, shaders GLSL)
//  · Assimp: importación de modelos .obj del mobiliario
//  · Iluminación local de Phong por fragmento (8.2.2)
//  · Contadores de triángulos y draw calls por fotograma (8.2.3 / HE5)
// =====================================================================
#pragma once
#include "GL.h"
#include <string>
#include <vector>
#include "Matematica.h"

// Tramo de una malla que usa una textura (un material del modelo)
struct Tramo { int primero = 0, cantidad = 0; GLuint tex = 0; };

struct Malla {
    GLuint vbo = 0;
    int    numVertices = 0;
    bool   conColor = false;
    bool   conUV = false;                   // formato: posición, normal, color, uv (11 floats)
    std::vector<Tramo> tramos;              // texturas por material (vacío = sin textura)
    Vec3   mitadOriginal = Vec3(1, 1, 1);   // tamaño real del modelo (m)
    float  minY = 0;                        // punto más bajo (cargarPartes)
};

struct CajaColor { AABB caja; Vec3 color; };
struct Luz { Vec3 pos; Vec3 color; };
struct ParteModelo { std::string nombre; Malla malla; };

// Geometría básica (como las cuádricas de GLU, que no existen en la web):
// cilindro y cono a lo largo de +z desde z = 0, disco en z = 0, esfera centrada
void geoCilindro(float radioBase, float radioTope, float alto, int lados);
void geoDisco(float radio, int lados);
void geoEsfera(float radio, int lados, int pisos);

// Guarda el búfer trasero actual como BMP de 24 bits o como PNG
bool guardarBMP(const std::string& ruta, int ancho, int alto);
bool guardarPNG(const std::string& ruta, int ancho, int alto);

enum Patron { P_NINGUNO = 0, P_BALDOSA = 1, P_CESPED = 2, P_FRANJAS = 3, P_CONCRETO = 4, P_MURO = 5, P_PISTA = 6, P_TEJAS = 7, P_VIDRIO_ROTO = 8 };

class Renderizador {
public:
    static const int MAX_LUCES = 16;

    bool inicializar();
    // Carga OBJ/GLB/glTF (con texturas embebidas o externas). giroY rota el modelo
    // en grados antes de normalizarlo (para orientar modelos de distintas fuentes).
    // normalizar = false conserva las coordenadas reales (escenas completas como el parque)
    int  cargarModelo(const std::string& nombre, const std::string& ruta, float giroY = 0, bool normalizar = true);   // -1 si falla
    int  registrarModelo(const std::string& nombre, const std::vector<float>& datos, const std::vector<Tramo>& tramos,
                         bool hayTextura, const Vec3& mitad);
    // Texturas (PNG/JPG en archivo o en memoria; se reducen a ladoMax y llevan mipmaps)
    GLuint cargarTextura(const std::string& ruta, int ladoMax = 1024);
    GLuint cargarTexturaMemoria(const unsigned char* datos, int bytes, int ladoMax = 1024);
    GLuint subirTextura(const unsigned char* rgba, int ancho, int alto, int ladoMax = 1024);
    // Al hornear: reduce la imagen a ladoMax (ladoAlfa si tiene transparencias) y la
    // vuelve a comprimir (JPEG si es opaca)
    static void optimizarImagen(std::vector<unsigned char>& bytes, int ladoMax = 1024, int ladoAlfa = 512);
    void   textura(GLuint tex);              // 0 = sin textura
    int  modelo(const std::string& nombre) const;
    // Carga un OBJ con varios objetos ("o nombre") sin normalizar (metros reales):
    // una malla por objeto, con el color difuso de cada material.
    bool cargarPartes(const std::string& ruta, std::vector<ParteModelo>& partes);
    const Malla& malla(int id) const { return modelos[id]; }

    // datos intercalados: pos(3) normal(3) [color(3)] [uv(2)]
    Malla subirMalla(const std::vector<float>& datos, bool conColor, bool conUV = false);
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

    // ---- sombras del sol (shadow mapping con filtrado PCF) ----
    bool iniciarSombras(int tam = 2048);
    // Prepara la pasada de profundidad vista desde el sol, centrada en "centro"
    // y cubriendo un cuadrado de lado 2·radio. Entre comenzar y terminar se
    // dibujan los objetos que proyectan sombra.
    void comenzarSombra(const Vec3& centro, const Vec3& dirSol, float radio);
    void terminarSombra(int anchoVentana, int altoVentana);
    void aplicarSombra(bool activa);           // en la pasada principal
    bool sombrasListas() const { return fboSombra != 0; }
    bool enPasadaSombra() const { return pasadaSombra; }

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
    GLint uConTextura = -1, uTextura = -1;
    GLint uMatSombra = -1, uSombra = -1, uUsarSombra = -1;
    GLuint fboSombra = 0, texSombra = 0, progSombra = 0;
    int    tamSombra = 2048;
    bool   pasadaSombra = false;
    float  matSombra[16];
    GLuint compilar(GLenum tipo, const char* fuente);
};
