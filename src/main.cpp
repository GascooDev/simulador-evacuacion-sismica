// =====================================================================
//  Simulación y Evaluación de la Evacuación de Personas en Entornos 3D
//  con Física Realista ante Eventos Sísmicos
//  Autor: Diego Enrique Gasco Ramirez — Computación Gráfica Avanzada (UNT)
//
//  Librerías: GLFW (ventana/entrada), GLEW (OpenGL moderno), freeglut
//  (fuentes de texto), GLU (proyección, cuádricas), Assimp (modelos 3D),
//  SDL2 (audio), OpenGL.
// =====================================================================
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include <SDL2/SDL.h>           // con SDL2main, main() pasa a ser SDL_main()
#include "GL.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif
#include "Sesion.h"
#include "Cache.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <filesystem>

int ejecutarPruebasColision();
int ejecutarPruebasMuros();
int ejecutarGaleria(const std::string& recursos);

static std::string buscarRecursos(const char* argv0) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidatos = {"assets", "../assets", "../../assets"};
    std::error_code ec;
    fs::path exe = fs::absolute(argv0, ec).parent_path();
    candidatos.push_back(exe / "assets");
    candidatos.push_back(exe / ".." / "assets");
    for (const auto& c : candidatos)
        if (fs::exists(c / "escenario" / "parque_suelo.txt", ec)) return c.string();
    std::printf("[Aviso] No se encontró la carpeta assets/: se usarán cajas en lugar de modelos.\n");
    return "assets";
}

static void ayuda() {
    std::printf(
        "Uso: SimuladorSismo [opciones]\n"
        "  --semilla N            escenario reproducible (bloqueo, escombros, acelerograma)\n"
        "  --pga X                aceleración pico del suelo en g (por defecto 0.35)\n"
        "  --acelerograma f.csv   usar un registro real: columnas t, ax(g), az(g) [, ay(g)]\n"
        "  --ventana 1280x720     tamaño de la ventana\n"
        "  --pantalla-completa\n"
        "  --sin-sonido\n"
        "  --exploracion S        duración de la fase de reconocimiento en segundos\n"
        "  --demo                 iniciar en modo demostración (piloto automático)\n"
        "  --dificultad N         basico | intermedio | avanzado (por defecto intermedio)\n"
        "  --primera-persona      iniciar con la cámara en los ojos del personaje\n"
        "  --segunda-persona      iniciar con la cámara delante, mirando al personaje\n"
        "  --tercera-persona      iniciar con la cámara detrás del personaje (predeterminado)\n"
        "  --capturas S           guardar una captura PNG cada S segundos (resultados/capturas)\n"
        "  --salir-al-terminar    cerrar al mostrar los resultados\n"
        "  --test-colisiones      ejecutar las pruebas reproducibles del motor físico y salir\n"
        "  --hornear carpeta      guardar los modelos procesados (versión web) y salir\n"
        "  --test-muros           comprobar que nadie atraviesa muros, ventanas, puertas ni el bloqueo\n"
        "  --galeria              guardar capturas de los personajes en resultados/galeria y salir\n");
}

#ifdef __EMSCRIPTEN__
// Puente con la página (web/shell.html): palanca, arrastre para mirar y botones
static Simulador* g_web = nullptr;
static bool g_tactil = false;
static void (*g_aplicarTamano)() = nullptr;
// GLFW de Emscripten pide pantalla completa por su cuenta si el tamaño coincide con el
// de la pantalla (y descoloca el lienzo): se le da un punto menos
static int altoSinPantallaCompleta(int w, int h) {
    return EM_ASM_INT({ return ($0 == screen.width && $1 == screen.height) ? $1 - 1 : $1; }, w, h);
}
extern "C" {
EMSCRIPTEN_KEEPALIVE void tactilActivar() { g_tactil = true; if (g_aplicarTamano) g_aplicarTamano(); }
EMSCRIPTEN_KEEPALIVE void tactilMover(float x, float y, int correr) { if (g_web) g_web->tactilMover(x, y, correr != 0); }
EMSCRIPTEN_KEEPALIVE void tactilMirar(float dx, float dy) { if (g_web) g_web->tactilMirar(dx, dy); }
EMSCRIPTEN_KEEPALIVE void tactilTecla(int tecla) { if (g_web) g_web->tactilTecla(tecla); }
EMSCRIPTEN_KEEPALIVE void tactilToque(float x, float y) { if (g_web) g_web->tactilToque(x, y); }
EMSCRIPTEN_KEEPALIVE int  tactilEstado() { return g_web ? g_web->estadoTactil() : 0; }
EMSCRIPTEN_KEEPALIVE float tactilAltoHud() { return g_web ? g_web->altoHud() : 700.0f; }
}
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);   // tildes en la consola de Windows
#endif
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // registro inmediato en consola
    Configuracion cfg;
    bool galeria = false;
    std::string horno;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto sig = [&]() -> const char* { return (i + 1 < argc) ? argv[++i] : ""; };
        if (a == "--semilla") { cfg.semilla = (unsigned)std::strtoul(sig(), nullptr, 10); cfg.semillaFija = true; }
        else if (a == "--pga") cfg.pga = (float)std::atof(sig());
        else if (a == "--acelerograma") cfg.acelerograma = sig();
        else if (a == "--ventana") std::sscanf(sig(), "%dx%d", &cfg.ancho, &cfg.alto);
        else if (a == "--pantalla-completa") cfg.pantallaCompleta = true;
        else if (a == "--sin-sonido") cfg.sinSonido = true;
        else if (a == "--exploracion") cfg.exploracion = (float)std::atof(sig());
        else if (a == "--demo") cfg.demo = true;
        else if (a == "--dificultad") {
            std::string d = sig();
            cfg.dificultad = (d == "basico" || d == "básico" || d == "0") ? DIF_BASICO
                           : (d == "avanzado" || d == "2") ? DIF_AVANZADO : DIF_INTERMEDIO;
        }
        else if (a == "--tercera-persona") cfg.vista = 2;
        else if (a == "--segunda-persona") cfg.vista = 1;
        else if (a == "--primera-persona") cfg.vista = 0;
        else if (a == "--capturas") cfg.capturaCada = (float)std::atof(sig());
        else if (a == "--salir-al-terminar") cfg.salirAlTerminar = true;
        else if (a == "--test-colisiones") return ejecutarPruebasColision();
        else if (a == "--test-muros") return ejecutarPruebasMuros();
        else if (a == "--galeria") galeria = true;
        else if (a == "--hornear") horno = sig();
        else if (a == "--ayuda" || a == "-h" || a == "--help") { ayuda(); return 0; }
        else std::printf("Opción desconocida: %s (usa --ayuda)\n", a.c_str());
    }
    cfg.pga = limitar(cfg.pga, 0.05f, 1.2f);

#ifndef __EMSCRIPTEN__
    glutInit(&argc, argv);      // freeglut: fuentes bitmap (HUD) y vectoriales (carteles 3D)
#endif
    if (!horno.empty()) {       // hornea todos los modelos para la versión web y sale
        g_carpetaHorno = horno;
        cfg.sinSonido = true;
        Simulador sim;
        bool ok = sim.iniciar(cfg, "assets");
        sim.cerrar();
        std::printf(ok ? "Modelos horneados en %s\n" : "No se pudo hornear en %s\n", horno.c_str());
        return ok ? 0 : 1;
    }
    if (galeria) return ejecutarGaleria(buscarRecursos(argv[0]));

#ifdef __EMSCRIPTEN__
    // en el navegador: el lienzo ocupa la ventana y el navegador marca el ritmo
    static Simulador* web = new Simulador();
    g_web = web;
    // Calidad automática: si el equipo no llega a 40 fps se dibuja a menor
    // resolución interna (el lienzo sigue ocupando toda la ventana, el
    // navegador lo escala), hasta el 55 %; si sobra rendimiento, se recupera.
    static float escala = 1.0f;
    static int anchoLienzo = 0, altoLienzo = 0;
    static auto aplicarTamano = [] {
        int w = EM_ASM_INT({ return window.innerWidth; }), h = EM_ASM_INT({ return window.innerHeight; });
        float base = 1.0f;
        if (g_tactil) {                    // celular: pantalla pequeña y densa, un poco más de resolución
            base = std::min(1.5f, (float)EM_ASM_DOUBLE({ return window.devicePixelRatio || 1; }));
            web->activarTactil(h);
        }
        const int an = std::max(320, (int)(w * base * escala)), al = std::max(240, (int)(h * base * escala));
        anchoLienzo = an; altoLienzo = al;
        web->cambiarTamano(anchoLienzo, altoLienzo);
    };
    cfg.ancho = EM_ASM_INT({ return window.innerWidth; });
    cfg.alto  = altoSinPantallaCompleta(cfg.ancho, EM_ASM_INT({ return window.innerHeight; }));
    if (!web->iniciar(cfg, "assets")) { std::printf("No se pudo iniciar el simulador.\n"); return 1; }
    g_aplicarTamano = +[] { aplicarTamano(); };
    if (g_tactil) aplicarTamano();
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false,
        [](int, const EmscriptenUiEvent*, void*) -> EM_BOOL { aplicarTamano(); return EM_TRUE; });
    emscripten_set_pointerlockchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, nullptr, false,
        [](int, const EmscriptenPointerlockChangeEvent* e, void*) -> EM_BOOL { if (!e->isActive) web->ratonPerdido(); return EM_FALSE; });
    emscripten_set_main_loop([] {
        // al entrar o salir de pantalla completa el navegador puede cambiar el lienzo por su cuenta
        if (anchoLienzo > 0 && EM_ASM_INT({ return (Module.canvas.width != $0 || Module.canvas.height != $1) ? 1 : 0; }, anchoLienzo, altoLienzo))
            aplicarTamano();
        web->cuadro();
        static double tPrevio = emscripten_get_now(), tRevision = 0;
        double ahora = emscripten_get_now();
        tRevision += (ahora - tPrevio) / 1000.0; tPrevio = ahora;
        if (tRevision < 3.0) return;
        tRevision = 0;
        if (EM_ASM_INT({ return document.hidden ? 1 : 0; })) return;   // pestaña oculta: no cuenta
        float f = web->fps();
        float antes = escala;
        if (f < 40.0f && escala > 0.56f) escala = std::max(0.55f, escala - 0.15f);
        else if (f > 80.0f && escala < 1.0f) escala = std::min(1.0f, escala + 0.15f);
        if (escala != antes) {
            std::printf("[Calidad] %.0f fps: resolución interna al %.0f %%\n", f, escala * 100);
            aplicarTamano();
        }
    }, 0, 1);
    return 0;
#else
    Simulador sim;
    if (!sim.iniciar(cfg, buscarRecursos(argv[0]))) {
        std::printf("No se pudo iniciar el simulador.\n");
        return 1;
    }
    sim.ejecutar();
    sim.cerrar();
    return 0;
#endif
}
