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
#include <GL/glew.h>
#include <GL/freeglut.h>
#include "Sesion.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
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
        if (fs::exists(c / "escenario" / "parque.glb", ec)) return c.string();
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
        "  --test-muros           comprobar que nadie atraviesa muros, ventanas, puertas ni el bloqueo\n"
        "  --galeria              guardar capturas de los personajes en resultados/galeria y salir\n");
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);   // tildes en la consola de Windows
#endif
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // registro inmediato en consola
    Configuracion cfg;
    bool galeria = false;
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
        else if (a == "--ayuda" || a == "-h" || a == "--help") { ayuda(); return 0; }
        else std::printf("Opción desconocida: %s (usa --ayuda)\n", a.c_str());
    }
    cfg.pga = limitar(cfg.pga, 0.05f, 1.2f);

    glutInit(&argc, argv);      // freeglut: fuentes bitmap (HUD) y vectoriales (carteles 3D)
    if (galeria) return ejecutarGaleria(buscarRecursos(argv[0]));

    Simulador sim;
    if (!sim.iniciar(cfg, buscarRecursos(argv[0]))) {
        std::printf("No se pudo iniciar el simulador.\n");
        return 1;
    }
    sim.ejecutar();
    sim.cerrar();
    return 0;
}
