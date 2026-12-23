// =====================================================================
//  Escenario.h — Módulo 2: Escenario 3D (edificación de un piso)
//  Elementos estructurales (muros, columnas, losa) y no estructurales
//  (mobiliario, estantes, luminarias, ventanas), zonas seguras, salidas,
//  señalización, punto de reunión y obstáculos dinámicos (8.1.2).
//
//  Planta (metros, x → este, z → norte):
//      z=16 ┌───────────┬───────────┬───────────┐
//           │ Aula 101  │ Aula 102  │ Laborat.  │
//      z=9  ├──┤ ├──────┴──┤ ├──────┴───┤ ├────┤
//   Salida A    Pasillo (bloqueo posible al oeste o al este)
//      z=7  ├────┤ ├─────┬──┤ ├──┬──────    ───┤
//           │ Biblioteca  │ Oficina  │   Hall  │
//      z=0  └─────────────┴──────────┴──┤B├────┘  Salida B
//     x=0                                    x=24   Punto de reunión: SO exterior
// =====================================================================
#pragma once
#include "Matematica.h"
#include "Fisica.h"
#include "Render.h"
#include "Dificultad.h"
#include <string>
#include <vector>

struct Sala        { std::string nombre; AABB area; };
struct ZonaSegura  { AABB area; std::string sala; Vec3 cartel; int dirCartel; int ocupacion = 0; };
struct Salida      { std::string nombre; AABB umbral; Vec3 cartel; int dirCartel; Vec3 exterior; };
struct Ventana     { Vec3 centro; bool paraleloX; float ancho, alto; bool rota = false; };
struct Lampara     { Vec3 anclaje; float L; float ux = 0, uz = 0, vx = 0, vz = 0; bool fragil = false, caida = false, encendida = true; float parpadeo = 0; };
struct Flecha      { Vec3 pos; float angulo; };
struct Particula   { Vec3 p, v; float vida, vidaMax, tam; Vec3 color; int tipo; };
enum TipoSonido    { S_IMPACTO, S_IMPACTO_FUERTE, S_VIDRIO, S_LAMPARA, S_CRUJIDO, S_CHISPA, S_DERRUMBE };
struct Sonido      { int tipo; float fuerza; Vec3 pos; bool posicional = true; };
// Aviso de un escombro a punto de caer: polvo que cae del techo antes del impacto
struct Aviso       { Vec3 pos; float t; int tipo; };

class Escenario {
public:
    // dirección de carteles: 0 = mira a +x, 1 = -x, 2 = +z, 3 = -z
    std::vector<CajaColor>  muros;        // sólidos estructurales (colisionan)
    std::vector<CajaColor>  decoracion;   // pizarras, marcos (no colisionan)
    std::vector<Sala>       salas;
    std::vector<ZonaSegura> zonas;
    std::vector<Salida>     salidas;
    std::vector<Ventana>    ventanas;
    std::vector<Lampara>    lamparas;
    std::vector<Flecha>     flechas;
    std::vector<Particula>  particulas;
    std::vector<Sonido>     sonidos;      // pendientes para el módulo de audio
    std::vector<Luz>        lucesEmergencia;
    struct Arbol { Vec3 p; float h; };
    std::vector<Arbol> arboles;
    std::vector<AABB>  soloColision;      // troncos de árboles (se dibujan con GLU)

    AABB  edificio = AABB(Vec3(0, 0, 0), Vec3(24, 3.2f, 16));
    AABB  puntoReunion = AABB(Vec3(-10, 0, -10), Vec3(-4, 0.1f, -4));
    float altura = 3.2f;
    int   bloqueo = 0;                    // 0 = pasillo oeste (anula Salida A), 1 = pasillo este
    Vec3  bloqueoPos;
    bool  corteEnergia = false;
    std::vector<int> idxBloqueo;          // cuerpos que forman el bloqueo del pasillo
    std::vector<Vec3> iniciosJugador;

    // ---- dificultad y peligros adicionales ----
    Dificultad dif;
    std::vector<Aviso> avisos;            // escombros anunciados (caen al cumplirse el aviso)
    std::vector<AABB>  vidrios;           // vidrios rotos en el piso (frenan y son riesgo)
    std::vector<Vec3>  montonesPos;       // dónde caerán los montones de escombros
    bool  vigaCreada = false;
    bool  cableActivo = false;
    Vec3  cablePos;                       // cable eléctrico caído con chispas
    float radioCable = 0.9f;
    float tProximoDirigido = 0;
    float tChispa = 0;

    void construirEstructura();                         // geometría fija
    void poblar(MundoFisico& f, Renderizador& r, unsigned semilla);   // mobiliario + elección de bloqueo
    void prepararRender(Renderizador& r);               // lotes estáticos (batching)

    // Lógica del evento sísmico (llamada en cada paso físico)
    void pasoFisico(float dt, const Vec3& aSuelo);
    void actualizar(float dt, float tSismo, bool sismoActivo, float intensidad, float aceleracionG, float pga,
                    MundoFisico& f, const Vec3& posJugador, bool jugadorProtegido);
    void procesarEventos(MundoFisico& f);
    void iniciarReplica();                              // reinicia los escombros para la réplica

    // Peligros para el usuario
    float factorPiso(const Vec3& p) const;              // 1 normal, < 1 sobre vidrios
    bool  enCable(const Vec3& p) const { return cableActivo && distanciaXZ(p, cablePos) < radioCable; }

    // Dibujo
    void dibujarOpacos(Renderizador& r, const MundoFisico& f, bool conTecho);
    void dibujarTransparentes(Renderizador& r, float tiempo);
    void dibujarTextos();
    void dibujarParticulas();
    void dibujarPeligros(float tiempo);   // cable, avisos de caída (sin shader)
    void dibujarCuerpo(Renderizador& r, const CuerpoRigido& b);
    std::vector<Luz> luces(const Vec3& cam, float tiempo) const;

    // Consultas para la evaluación
    int  zonaSeguraEn(const Vec3& p) const;
    int  salidaEn(const Vec3& p) const;
    bool dentroEdificio(const Vec3& p) const { return p.x > 0.05f && p.x < 23.95f && p.z > 0.05f && p.z < 15.95f; }
    bool enPuntoReunion(const Vec3& p) const { return puntoReunion.contieneXZ(p); }
    std::string zonaRiesgo(const Vec3& p, const MundoFisico& f) const;
    const Sala* salaEn(const Vec3& p) const;
    int  modeloLampara = -1;

private:
    Malla loteMuros, lotePiso, loteTecho, loteExterior, loteDecor, loteCerco;
    std::vector<CajaColor> piso, techo, exterior, cerco;
    int modelos[16];
    bool bloqueoCreado = false, panelSobreJugador = false;
    float tProximoEscombro = 0;
    int escombrosCreados = 0;
    void muroX(float z, float x0, float x1, std::vector<Vec3> huecos, const Vec3& color);
    void muroZ(float x, float z0, float z1, std::vector<Vec3> huecos, const Vec3& color);
    void crearBloqueo(MundoFisico& f);
    void crearMonton(MundoFisico& f, const Vec3& p, float ancho, float largo);
    void crearViga(MundoFisico& f);
    void anunciarEscombro(const Vec3& p, int tipo, float demora);
    void soltarEscombro(MundoFisico& f, const Vec3& p, int tipo);
    void polvoEn(const Vec3& p, int n, float radio);
    void dibujarCartel(Renderizador& r, const Vec3& c, int dir, float ancho, float alto, const Vec3& color);
};
