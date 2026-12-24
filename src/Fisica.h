// =====================================================================
//  Fisica.h — Módulo 3: Simulación física de cuerpos rígidos
//  · Integración Euler semi-implícita con paso fijo (8.3.1)
//  · Fase amplia "barrido y poda" + fase estrecha AABB (8.3.2)
//  · Impulsos con restitución y fricción de Coulomb |ft| ≤ μ·fn
//  · Detección continua (CCD) por subpasos para evitar el efecto túnel
//  · Cuerpos dormidos (sleeping)
//  · Excitación sísmica en el marco del edificio: fuerza -m·a_g(t) (8.3.3)
//    → deslizamiento cuando a > μ·g, balanceo/vuelco cuando a/g > B/H
// =====================================================================
#pragma once
#include "Matematica.h"
#include <vector>

// Altura que una persona trepa (o salta) sin rodear: montones de escombros con una
// plancha encima. Por encima de esto (carpetas 0,76 m, la losa del bloqueo 1,1 m) hay
// que rodear: la navegación lo marca como obstáculo y los ocupantes no lo trepan.
constexpr float TREPABLE = 0.65f;

enum TipoCuerpo {
    T_CAJA, T_PUPITRE, T_MESA, T_ESTANTE, T_MONITOR, T_ARCHIVADOR, T_LAMPARA,
    T_LIBRO, T_ESCOMBRO, T_VIGA, T_PLANCHA, T_BANCA, T_MACETA, T_MOSTRADOR, T_TEJA
};

struct CuerpoRigido {
    Vec3  pos, mitad, vel;          // centro, semiejes y velocidad (marco del edificio)
    float masa = 10.0f;
    float mu   = 0.4f;              // coeficiente de fricción estática de Coulomb (μs)
    float factorCinetico = 0.75f;   // μk = factor·μs (fricción cinética al deslizar)
    float rest = 0.2f;              // coeficiente de restitución
    int   tipo = T_CAJA;
    int   modelo = -1;              // índice de modelo Assimp (-1 = caja)
    Vec3  color = Vec3(0.7f, 0.7f, 0.7f);
    float yaw = 0;                  // orientación del modelo (0/90/180/270)
    bool  activo = true;

    // estado de contacto
    bool  apoyado = false;
    int   soporte = -1;             // -1 = suelo/estático, >=0 índice del cuerpo de abajo
    Vec3  velSoporte;
    bool  contactoEstatico = false; // (para las pruebas de colisión)
    bool  dormido = false;
    float tQuieto = 0;
    float tUltimoImpacto = -10;

    // balanceo y vuelco (bloque rígido de Housner)
    bool  puedeVolcar = false;
    int   ejeVuelco = 0;            // 0 ninguno, 1 = vuelca en X (gira en Z), 2 = vuelca en Z (gira en X)
    float signoVuelco = 1;
    float theta = 0, omega = 0;     // ángulo y velocidad angular de balanceo
    bool  volcado = false;
    Vec3  mitadOriginal;            // semiejes antes del vuelco (para dibujar)
    Vec3  pivote;                   // arista de giro
    bool  objetosSoltados = false;  // libros que caen del estante

    AABB  caja() const { return AABB::desdeCentro(pos, mitad); }
    float tope() const { return pos.y + mitad.y; }
    float semiejeMin() const { return std::min(mitad.x, std::min(mitad.y, mitad.z)); }
};

// Mapa de alturas del terreno (parque): celdas cuadradas con altura del suelo;
// las celdas de agua o no transitables se marcan aparte.
struct MapaAlturas {
    float x0 = 0, z0 = 0, tam = 0.25f;
    int   W = 0, H = 0;
    std::vector<float> h;
    std::vector<unsigned char> tipo;          // 0 suelo, 1 agua, 2 no transitable, 3 baranda
    // material de cada celda (para los pasos): c césped, t tierra, a asfalto, r arena,
    // m madera, l líneas, w agua, '-' sin dato (fuera del parque: 0)
    std::vector<char> material;
    bool  vacio() const { return W == 0; }
    char  materialEn(float x, float z) const {
        if (material.empty()) return 0;
        int i = (int)std::floor((x - x0) / tam), j = (int)std::floor((z - z0) / tam);
        if (i < 0 || j < 0 || i >= W || j >= H) return 0;
        return material[j * W + i];
    }
    // altura interpolada (bilineal) en (x, z); 0 fuera del mapa
    float altura(float x, float z) const {
        if (vacio()) return 0;
        float fx = (x - x0) / tam - 0.5f, fz = (z - z0) / tam - 0.5f;
        int i = (int)std::floor(fx), j = (int)std::floor(fz);
        if (i < 0 || j < 0 || i + 1 >= W || j + 1 >= H) return 0;
        float u = fx - i, v = fz - j;
        auto en = [&](int a, int b) { return h[b * W + a]; };
        return (en(i, j) * (1 - u) + en(i + 1, j) * u) * (1 - v) + (en(i, j + 1) * (1 - u) + en(i + 1, j + 1) * u) * v;
    }
};

enum TipoEventoFisico { EF_IMPACTO, EF_VUELCO, EF_SUELTA_OBJETOS };
struct EventoFisico { int tipo; Vec3 pos; float magnitud; int cuerpo; };

class MundoFisico {
public:
    std::vector<CuerpoRigido> cuerpos;
    std::vector<AABB> estaticos;      // muros, columnas, cercos
    std::vector<AABB> obstaculosPersonas;   // bancas, troncos, agua... (solo personas, no escombros)
    const MapaAlturas* terreno = nullptr;    // relieve del parque (puente, orillas)
    bool  sueloActivo = true;         // plano y = 0
    bool  ccd = true;                 // detección continua por subpasos
    float dt = 1.0f / 120.0f;         // paso fijo de 120 Hz (desacoplado del dibujo)
    float tiempo = 0;
    std::vector<EventoFisico> eventos;

    // estadísticas por paso (para el perfilador / matriz de operacionalización)
    int paresAmplios = 0, paresEstrechos = 0, contactos = 0, subpasos = 0;

    int  agregar(const CuerpoRigido& c);
    void limpiar() { cuerpos.clear(); eventos.clear(); tiempo = 0; }
    void prepararEstaticos();
    // Avanza un paso dt con la aceleración del suelo a_g (m/s²)
    void paso(const Vec3& aSuelo);
    int  cuerposDespiertos() const;

    // Colisión de un círculo (persona) con muros y obstáculos. Devuelve el índice
    // del cuerpo dinámico que tocó (o -1 si solo tocó estáticos, -2 si nada).
    // pieY = altura de los pies (salto o de pie sobre escombros) y pasoMax = lo
    // que se puede subir sin saltar: lo que queda por debajo de pieY + pasoMax
    // no bloquea (se pisa).
    int  colisionCirculo(Vec3& p, float radio, float alturaPersona, float pieY = 0.0f, float pasoMax = 0.3f) const;
    // Que ninguna parte del cuerpo atraviese un sólido: además del tronco (colisionCirculo)
    // se comprueban la cabeza, adelantada "alcanceCabeza" (al cubrirse se inclina ~0,4 m),
    // y los hombros/brazos; si algo toca, se desplaza a la persona entera.
    void contenerCuerpo(Vec3& pos, const Vec3& frente, float alto, float alcanceCabeza, bool hombros,
                        float radioTronco = 0.22f, float pasoMax = 0.3f) const;
    // Altura del apoyo bajo un círculo (piso = 0 o el tope de un objeto caído)
    // considerando solo lo que está por debajo de hastaY.
    float alturaSuelo(const Vec3& p, float radio, float hastaY) const;

private:
    float semiEspesorMinEstatico = 0.05f;
    bool  actualizarVuelco(CuerpoRigido& b, int idx, const Vec3& aIn, float gEff);
    void  completarVuelco(CuerpoRigido& b, int idx);
    void  resolverEstaticos(CuerpoRigido& b, int idx, bool& apoyadoArriba);
    void  resolverPares();
    void  resolverPar(int ia, int ib);
    void  impacto(CuerpoRigido& b, int idx, float rapidez);
};
