// =====================================================================
//  Sesion.h — Módulo 1: Gestión de sesión (inicio, fases y fin)
//  Une los módulos: escenario y renderizado, física, interacción,
//  navegación y evaluación, comunicados por eventos (bloqueo de un
//  acceso, ingreso a zona segura, fin del recorrido…).
//
//  Fases:  MENÚ → EXPLORACIÓN (CU-03/04) → ALERTA → SISMO (CU-05)
//          → EVACUACIÓN (CU-06/10/11) → RESULTADOS (CU-07/09)
// =====================================================================
#pragma once
#include <chrono>
#include "Matematica.h"
#include "Sismo.h"
#include "Fisica.h"
#include "Render.h"
#include "Escenario.h"
#include "Navegacion.h"
#include "Jugador.h"
#include "Evaluacion.h"
#include "Audio.h"
#include <string>
#include <deque>

struct GLFWwindow;

struct Configuracion {
    unsigned semilla = 0;
    bool  semillaFija = false;
    float pga = 0.35f;                 // aceleración pico del suelo (fracción de g)
    std::string acelerograma;          // CSV opcional: t, ax(g), az(g)[, ay(g)]
    int   ancho = 1280, alto = 720;
    bool  pantallaCompleta = false;
    bool  sinSonido = false;
    float exploracion = -1;            // duración de la fase de reconocimiento (s); -1 = aleatoria
    bool  demo = false;                // piloto automático desde el inicio
    int   dificultad = DIF_INTERMEDIO; // básico, intermedio o avanzado
    int   vista = 2;                   // cámara inicial: 0 = 1.ª, 1 = 2.ª, 2 = 3.ª persona
    float capturaCada = 0;             // guarda capturas PNG cada N s (0 = no)
    bool  salirAlTerminar = false;
};

class Simulador {
public:
    bool iniciar(const Configuracion& c, const std::string& carpetaRecursos);
    void ejecutar();
    void cuadro();                     // un fotograma (en la web lo llama el navegador)
    void cambiarTamano(int ancho, int alto);
    // --- pantalla táctil (la página web dibuja los botones y la palanca) ---
    void activarTactil(int altoPantalla);  // altoPantalla = alto en puntos de la pantalla
    void tactilMover(float x, float y, bool correr);
    void tactilMirar(float dx, float dy);
    void tactilTecla(int tecla);           // un botón equivale a pulsar una tecla
    void tactilToque(float x, float y);    // toque en el menú (0..1 desde arriba a la izquierda)
    int  estadoTactil() const;             // fase, pausa, postura… para mostrar los botones que tocan
    float altoHud() const;
    void ratonPerdido();                 // web: el navegador soltó el ratón (Esc)
    float fps() const { return fpsSuave; }
    void cerrar();

private:
    Configuracion cfg;
    GLFWwindow* ventana = nullptr;
    int anchoFb = 1280, altoFb = 720;
    bool tactil = false;
    int  altoPantalla = 0;
    void medidasHud(float& W, float& H) const;   // tamaño de la interfaz 2D (en el celular no se encoge de más)

    Renderizador    rend;
    Personajes      personajes;
    Escenario       esc;
    MundoFisico     fisica;
    MovimientoSuelo sismo;
    MovimientoSuelo replica;           // réplica durante la evacuación
    Dificultad      dif;
    Navegacion      nav;
    GestorAgentes   agentes;
    Jugador         jug;
    Evaluador       eval;
    Audio           audio;

    Fase  fase = F_MENU;
    bool  pausa = false, instrucciones = false, minimapa = true, depuracion = false;
    bool  mostrarRuta = false, piloto = false, ratonCapturado = false;
    float tSesion = 0, tFase = 0, tSismo = -1, duracionExploracion = 40;
    float acumulador = 0, tNav = 0, tRuta = 0, tPiloto = 0, tReloj = 0, tCaptura = 0;
    float polvo = 0, destello = 0, msFisica = 0, msFrame = 16, fpsSuave = 60;
    unsigned semillaActual = 1;
    std::vector<int> ocupacion;
    std::vector<Vec3> ruta, rutaPiloto;
    size_t wpPiloto = 0;
    double ratonX = 0, ratonY = 0;
    bool  primerRaton = true;
    int   errRiesgoPrevio = 0, zonasPrevias = 0, salidasPrevias = 0;
    bool  bloqueoAvisado = false;
    float tResultados = 0;
    float tReplica = -1, inicioReplica = 20;
    bool  replicaHecha = false;
    float tAvisoCable = 0, tAvisoVidrio = -10;
    float tAvisoPeligro = 0;
    float tAvisoPuerta = 0;                // aviso al empujar una puerta cerrada
    int   recostadosVistos = 0;            // postes recostados ya incorporados a la navegación
    float tUltimoAviso = -1, tLatido = 0, tLadrido = 3;   // sonidos: avisos, latido, ladridos de Max
    int   estrellasSonadas = 0; bool fanfarria = false;
    bool  reunionExplicada = false;
    // Rover, el perro de la escuela: espera en el punto de reunión con sus animaciones
    // (el modelo está sentado y no trae clips para desplazarse)
    struct Mascota { int modelo = -1; Vec3 pos; float yaw = 0; PosePersona pose; float tDecidir = 0; bool festejo = false; };
    Mascota perro;
    void actualizarPerro(float dt, float intensidad);
    // Max, el pastor alemán: pasea, huye a campo abierto con el sismo y sigue al grupo
    struct Paseante { int modelo = -1; Vec3 pos; float yaw = 0; PosePersona pose; std::vector<Vec3> ruta;
                      size_t wp = 0; float tDecidir = 0; int etapa = 0; };
    Paseante pastor;
    void actualizarPastor(float dt, float intensidad);
    int   superficieEn(const Vec3& p) const;   // tipo de suelo bajo los pies (sonido de los pasos)
    float faseZancada = 0;                     // para los pasos (audio)
    std::chrono::high_resolution_clock::time_point anterior;
    int   saltosOidos = 0;                     // saltos ya sonados
    float tLadridoRover = 12;
    int   capturas = 0;

    struct Mensaje { std::string texto; float t; Vec3 color; };
    std::deque<Mensaje> mensajes;

    void nuevaSesion();
    void cambiarFase(Fase f);
    void actualizar(float dt);
    void pasoSimulacion(float dt);
    void dibujar();
    void dibujarHUD();
    void dibujarResultados();
    void dibujarDetalles();             // estadísticas completas y rendimiento ([TAB] en los resultados)
    bool verDetalles = false;
    void dibujarMenu();
    void dibujarInstrucciones();
    void pilotoAutomatico(float dt);
    void mensaje(const std::string& t, const Vec3& c);
    void trazarFlechas();
    void reproducir(const Sonido& s);   // sonido 3D: panorámica y atenuación según el oyente
    void danio(float cantidad, const std::string& causa);
    void capturarRaton(bool si);
    static AABB botonDificultad(int k, float W, float H);
    void guardarCaptura(const std::string& ruta);
    bool sesionActiva() const { return fase >= F_EXPLORACION && fase <= F_EVACUACION; }

    static void cbTeclado(GLFWwindow* w, int tecla, int scancode, int accion, int mods);
    static void cbRaton(GLFWwindow* w, double x, double y);
    static void cbTamano(GLFWwindow* w, int ancho, int alto);
    void teclado(int tecla, int accion);
};
