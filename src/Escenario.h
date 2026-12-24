// =====================================================================
//  Escenario.h — Módulo 2: Escenario 3D (salón de clases y parque)
//  El salón es el modelo "classroom" a escala real (11 × 11,2 m, 4 m de
//  alto) con su mobiliario convertido en cuerpos rígidos, muros con puertas
//  y ventanas, columnas, zonas seguras y señalización. Al sur está el
//  parque (modelo "Park"), donde queda el punto de reunión.
//
//  Planta (metros, x → este, z → norte):
//      z=30.7 ┌──────────────────────┐
//             │ pizarra   mesas      ├─ Puerta B (este)
//             │           y sillas   │
//      z=19.5 └────────┤A├───────────┘
//                 plaza (z 16.6 – 19.5)
//      z=16.6 ┌──────── parque 40.8 × 33.2 m ────────┐
//             │        laguna, puente, bancas        │
//             │  punto de reunión (x -8..-3, z -13.7..-9.7)
//      z=-16.6└──────────────────────────────────────┘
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
enum TipoSonido    { S_IMPACTO, S_IMPACTO_FUERTE, S_VIDRIO, S_LAMPARA, S_CRUJIDO, S_CHISPA, S_DERRUMBE, S_ALARMA_AUTO,
                     S_LADRIDO, S_LADRIDO_GRANDE, S_SILBATO, S_GEMIDO };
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
    std::vector<AABB>  soloColision;      // sólidos adicionales (no se dibujan)

    AABB  edificio = AABB(Vec3(-5.51f, 0, 19.5f), Vec3(5.51f, 4.0f, 30.74f));
    AABB  puntoReunion = AABB(Vec3(-8.0f, 0, -13.75f), Vec3(-3.0f, 0.1f, -9.75f));
    float altura = 4.0f;
    int   bloqueo = 0;                    // 0 = colapso en la puerta A, 1 = en la puerta B

    // ---- parque ----
    MapaAlturas terreno;                  // relieve (puente, orillas de la laguna)
    std::vector<AABB> obstaculosParque;   // bancas, mesas, juegos, troncos y agua
    std::vector<AABB> aguaCajas;          // la laguna (minimapa)

    // ---- peligros exteriores y punto de reunión justificado ----
    // Todo lo que puede caer (postes de luz, árboles, elementos de la fachada) o
    // electrocutar (cable) tiene un radio de peligro = su altura + un margen.
    // El punto de reunión se elige en el parque donde la distancia al peligro más
    // cercano, descontado su radio, es máxima; ningún poste se instala cerca de él.
    struct Peligro { Vec3 c; float radio; int tipo; };      // tipo: PE_*
    enum { PE_POSTE = 0, PE_ARBOL, PE_FACHADA, PE_CABLE };
    std::vector<Peligro> peligros;
    struct Poste {
        Vec3 base; float altura = 6.0f;
        bool fragil = false, cayendo = false, caido = false, golpeo = false;
        float theta = 0, omega = 0, tInicio = 0; Vec3 dir;
        float tAviso = -1;        // ≥ 0: cruje y se tambalea antes de caer (1,4 s)
        bool recostado = false;   // chocó al caer con una estructura y quedó apoyado en ella
        int  sobreAuto = -1;      // ≥ 0: en cada partida cae sobre ese auto (en tProgramado s)
        float tProgramado = -1;
        unsigned golpes = 0;      // a quién ya golpeó (bit por persona)
    };
    std::vector<Poste> postes;
    struct Auto { Vec3 pos; float yaw; bool alarma = false; float tAlarma = 0;
                  bool destruido = false;     // le cayó un poste: aplastado, sin vidrios
                  int idxSolo = -1;           // su caja en soloColision (y en MundoFisico::estaticos)
                };
    std::vector<Auto> autos;
    int   modeloAuto = -1;
    float holguraReunion = 0;             // m libres entre el punto de reunión y el peligro más cercano
    std::string peligroCercanoReunion;
    std::string justificacionReunion;
    void  elegirPuntoReunion();
    void  colocarPostes();
    float distanciaPeligro(const Vec3& p, int* tipo = nullptr) const;   // < 0: dentro de un radio de peligro
    const char* nombrePeligro(int tipo) const;
    // un poste que cae: devuelve true (una vez) si su extremo barre la posición p
    // ¿un poste que cae alcanza a esta persona? (bit: 1 usuario, 2.. ocupantes, 64 perro)
    bool  posteGolpea(const Vec3& p, float altoPersona, unsigned bit = 1);
    // Postes dañados: pueden ceder en cualquier momento desde el sismo hasta el final
    // de la evacuación (más con temblor y si alguien pasa cerca). Se llama cada fotograma.
    void  pasoPostes(float dt, float intensidad, MundoFisico& f, const Vec3& posJug);
    int   posteAvisando = -1;     // índice del poste que empezó a crujir (Sesion lo lee y lo borra)
    // ¿el poste, inclinado theta hacia dir, toca alguna estructura? (devuelve el punto)
    bool  posteChoca(const Poste& p, float theta, const MundoFisico& f, Vec3* contacto = nullptr) const;
    bool  avanzarCaida(Poste& p, float dt, const MundoFisico& f, Vec3* toque) const;
    int   modeloParque = -1, modeloPizarra = -1;
    Vec3  pizarraCentro, pizarraMitad;
    std::vector<Vec3> iniciosAgentes;     // lugares de los ocupantes (junto a las sillas)
    // árboles decorativos alrededor del salón (modelo "Tree with Falling Leaves")
    struct Decorado { Vec3 pos; float yaw; };
    std::vector<Decorado> arbolesOtono;
    int   modeloArbol = -1;
    // pinos (Evergreen Tree) en el lugar de los árboles originales del parque
    struct Pino { Vec3 pos; float yaw, escala; };
    std::vector<Pino> pinos;
    std::vector<AABB> solidosParque;      // bancas, mesas, juegos y troncos (sin las celdas de agua del mapa)
    int   postesRecostados = 0;
    float relojPostes = 0;                // s desde que empezó el sismo (para la caída programada)
    void  destruirAuto(Auto& a, MundoFisico& f, const Vec3& golpe);           // cambia cuando un poste queda apoyado: hay que recalcular rutas
    int   modeloPino = -1;
    std::vector<AABB> zonasEscombro;      // donde pueden caer escombros (interior y fachadas)
    bool  cargarParque(Renderizador& r, const std::string& carpetaEscenario);
    std::string rutaMuebles = "assets/escenario/aula_muebles.txt";
    Vec3  bloqueoPos;
    bool  corteEnergia = false;
    std::vector<int> idxBloqueo;          // cuerpos que forman el bloqueo del pasillo

    // ---- techo a dos aguas y puertas de salida ----
    float yAlero = 4.05f, yCumbrera = 6.0f, xAlero = 6.2f, zAlero0 = 18.9f, zAlero1 = 31.34f;
    float tProximaTeja = 0;
    // hoja de puerta: gira sobre la bisagra desde "cerrada" hacia "afuera" (abre hacia el exterior)
    struct Puerta { Vec3 bisagra, cerrada, afuera; float ancho = 0.8f, theta = 1.75f, omega = 0; };
    std::vector<Puerta> puertas;
    // cada hoja es sólida para las personas: 4 tramos (cajas) que siguen su giro,
    // guardados al final de MundoFisico::obstaculosPersonas desde idxHojas
    static constexpr int TRAMOS_HOJA = 4;
    std::vector<AABB> ventanasSolidas;              // ventanas (vidrio y marco): no se pasa por ellas, solo por las puertas
    size_t idxHojas = 0;
    void colisionPuertas(MundoFisico& f) const;
    // Antes del sismo las puertas están cerradas y nadie sale del salón; al empezar
    // el movimiento se abren hacia afuera y quedan oscilando como siempre
    bool puertasCerradas = false, puertasAbriendo = false;
    void cerrarPuertas(MundoFisico& f);
    void abrirPuertas();
    void moverPuertas(float dt, const Vec3& aSuelo);
    std::vector<AABB> hojasCerradas(const MundoFisico& f) const;   // cajas de las hojas (vacío si están abiertas)
    int  puertaCerradaEn(const Vec3& p) const;                     // salida cerrada junto a p (-1 si ninguna)
    bool cargarSueloParque(const std::string& carpeta);
    // Solo el edificio (muros, ventanasSolidas, hojas de puerta) con una puerta bloqueada: para
    // la prueba --test-muros. Devuelve el rectángulo interior del salón.
    AABB prepararPruebaMuros(MundoFisico& f, int puertaBloqueada);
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
    bool dentroEdificio(const Vec3& p) const { return edificio.inflado(-0.05f).contieneXZ(p); }
    bool enPuntoReunion(const Vec3& p) const { return puntoReunion.contieneXZ(p); }
    std::string zonaRiesgo(const Vec3& p, const MundoFisico& f) const;
    const Sala* salaEn(const Vec3& p) const;
    int  modeloLampara = -1;

private:
    Malla loteMuros, lotePiso, loteTecho, loteExterior, loteDecor, loteCerco;
    Malla loteTejado, loteBajoTejado, loteCumbrera;     // techo a dos aguas: tejas, alero/hastiales y cumbrera
    std::vector<CajaColor> piso, techo, exterior, cerco;
    int modelos[16];
    bool bloqueoCreado = false, panelSobreJugador = false;
    float tProximoEscombro = 0;
    int escombrosCreados = 0;
    void muroX(float z, float x0, float x1, std::vector<Vec3> huecos, const Vec3& color);
    void muroZ(float x, float z0, float z1, std::vector<Vec3> huecos, const Vec3& color);
    void crearBloqueo(MundoFisico& f);
    void crearMonton(MundoFisico& f, const Vec3& p, float ancho, float largo);
    void crearViga(MundoFisico& f, int salida);
    void anunciarEscombro(const Vec3& p, int tipo, float demora);
    void soltarEscombro(MundoFisico& f, const Vec3& p, int tipo);
    void soltarTeja(MundoFisico& f, const Vec3& p, const Vec3& vel);
    void construirTejado(Renderizador& r);
    void polvoEn(const Vec3& p, int n, float radio);
    void dibujarCartel(Renderizador& r, const Vec3& c, int dir, float ancho, float alto, const Vec3& color);
};
