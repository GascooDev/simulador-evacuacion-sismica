// =====================================================================
//  Sesion.cpp — Bucle principal, fases del ejercicio, dibujo e interfaz
// =====================================================================
#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif
#include "Sesion.h"
#include "HUD.h"
#include "GL.h"
#include <GLFW/glfw3.h>
#include <chrono>
#include <cstdio>
#include <sstream>
#include <ctime>
#include <fstream>
#include <filesystem>

using HUD::FUENTE_GRANDE;
using HUD::FUENTE_NORMAL;
using HUD::FUENTE_PEQUENA;

static const Vec3 BLANCO(1, 1, 1), VERDE(0.3f, 1.0f, 0.45f), ROJO(1.0f, 0.3f, 0.25f),
                  AMARILLO(1.0f, 0.88f, 0.25f), NARANJA(1.0f, 0.6f, 0.15f), CELESTE(0.5f, 0.85f, 1.0f),
                  GRIS(0.75f, 0.75f, 0.78f);

static std::string fmt(const char* f, double a) { char b[128]; std::snprintf(b, sizeof(b), f, a); return b; }
static std::string fmt2(const char* f, double a, double c) { char b[160]; std::snprintf(b, sizeof(b), f, a, c); return b; }

static const char* nombreTipo(int t) {
    switch (t) {
    case T_PUPITRE: return "pupitre"; case T_MESA: return "mesa"; case T_ESTANTE: return "estante";
    case T_MONITOR: return "monitor"; case T_ARCHIVADOR: return "archivador"; case T_LAMPARA: return "luminaria";
    case T_LIBRO: return "libro"; case T_ESCOMBRO: return "escombro"; case T_VIGA: return "viga";
    case T_PLANCHA: return "plancha de falso techo"; case T_BANCA: return "banca"; case T_MACETA: return "maceta";
    case T_MOSTRADOR: return "escritorio"; case T_TEJA: return "teja del techo"; default: return "objeto";
    }
}

// ---------------------------------------------------------------------
//  Inicialización: GLFW (ventana/entrada) + GLEW + recursos
// ---------------------------------------------------------------------
bool Simulador::iniciar(const Configuracion& c, const std::string& recursos) {
    cfg = c;
    if (!glfwInit()) { std::printf("[GLFW] No se pudo iniciar GLFW\n"); return false; }
    glfwWindowHint(GLFW_SAMPLES, 4);                       // antialiasing MSAA 4x
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_ALPHA_BITS, 0);                    // lienzo opaco: la página no se transparenta
#endif
    GLFWmonitor* monitor = cfg.pantallaCompleta ? glfwGetPrimaryMonitor() : nullptr;
    if (monitor) {
        const GLFWvidmode* m = glfwGetVideoMode(monitor);
        cfg.ancho = m->width; cfg.alto = m->height;
    }
    ventana = glfwCreateWindow(cfg.ancho, cfg.alto, "Simulador de Evacuación Sísmica 3D", monitor, nullptr);
    if (!ventana) { std::printf("[GLFW] No se pudo crear la ventana OpenGL\n"); glfwTerminate(); return false; }
    glfwMakeContextCurrent(ventana);
    glfwSwapInterval(1);                                   // sincronía vertical
#ifndef __EMSCRIPTEN__
    glewExperimental = GL_TRUE;
    GLenum e = glewInit();
    if (e != GLEW_OK) { std::printf("[GLEW] %s\n", glewGetErrorString(e)); return false; }
#endif
    while (glGetError() != GL_NO_ERROR) {}
    std::printf("[OpenGL] %s | %s | GLSL %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER),
                glGetString(GL_SHADING_LANGUAGE_VERSION));
    glfwSetWindowUserPointer(ventana, this);
    glfwSetKeyCallback(ventana, cbTeclado);
    glfwSetCursorPosCallback(ventana, cbRaton);
    glfwSetFramebufferSizeCallback(ventana, cbTamano);
    glfwGetFramebufferSize(ventana, &anchoFb, &altoFb);

    if (!rend.inicializar()) return false;
    rend.iniciarSombras(2048);
    HUD::cargarFuente(recursos + "/fuentes/aileron_64");
    // mobiliario (classroom y modelos del autor), personajes y parque
    const char* nombres[] = {"mesa", "silla", "estante", "escritorio", "taburete", "lampara", "pizarra", "arbol_otono", "auto", "pino"};
    for (const char* n : nombres) rend.cargarModelo(n, recursos + "/modelos/" + n + ".glb");
    if (personajes.cargar(rend, recursos + "/personajes3d")) agentes.personajes = &personajes;
    esc.rutaMuebles = recursos + "/escenario/aula_muebles.txt";
    esc.cargarParque(rend, recursos + "/escenario");

    esc.construirEstructura();
    esc.prepararRender(rend);
    if (!cfg.sinSonido) audio.iniciar();

    semillaActual = cfg.semillaFija ? cfg.semilla : (unsigned)std::time(nullptr);
    fase = F_MENU;
    nuevaSesion();          // prepara la escena para el fondo del menú
    fase = F_MENU;
    capturarRaton(false);
    if (cfg.demo) { piloto = true; nuevaSesion(); }
    return true;
}

void Simulador::cerrar() {
    audio.cerrar();
    if (ventana) glfwDestroyWindow(ventana);
    glfwTerminate();
}

// RF01 / CU-01: inicia sesión de entrenamiento y carga el escenario
void Simulador::nuevaSesion() {
    verDetalles = false; estrellasSonadas = 0; fanfarria = false; tLadrido = 3; tLadridoRover = 12; faseZancada = 0; saltosOidos = 0;
    if (!cfg.semillaFija) semillaActual = semillaActual * 1103515245u + 12345u;
    fijarSemilla(semillaActual);
    dif = Dificultad::crear(cfg.dificultad);
    esc.dif = dif;
    esc.poblar(fisica, rend, semillaActual);        // puertas abiertas: la navegación incluye las salidas
    if (!cfg.acelerograma.empty() && sismo.cargarCSV(cfg.acelerograma, cfg.pga)) {}
    else sismo.generar(semillaActual, cfg.pga);
    if (dif.replica > 0) replica.generar(semillaActual * 7u + 3u, cfg.pga * dif.replica, true);
    tReplica = -1; replicaHecha = false; inicioReplica = aleatorio(12.0f, 22.0f);
    tAvisoCable = 0; tAvisoVidrio = -10; tAvisoPeligro = 0; reunionExplicada = false; recostadosVistos = 0;
    std::vector<AABB> solidos = fisica.estaticos;
    solidos.insert(solidos.end(), fisica.obstaculosPersonas.begin(), fisica.obstaculosPersonas.end());
    nav.construir(solidos, 0.25f);
    nav.penalizarPeligros(esc, 2.0f);
    nav.actualizarDinamico(fisica, 0.18f);
    nav.calcularCampo(esc.puntoReunion);
    nav.replanificaciones = 0;
    trazarFlechas();
    esc.cerrarPuertas(fisica);                      // nadie sale del salón antes del sismo
    tAvisoPuerta = 0;
    agentes.crear(esc, nav);
    ocupacion.assign(esc.zonas.size(), 0);
    // el usuario empieza en un lugar libre del salón, lejos de la pizarra
    Vec3 p0 = nav.puntoHolgado(nav.puntoLibre(AABB(Vec3(-1.5f, 0, 21.0f), Vec3(4.8f, 0, 29.5f))), 1);
    for (int k = 0; k < 20; ++k) {
        bool cerca = false;
        for (const auto& a : agentes.agentes) if (distanciaXZ(a.pos, p0) < 0.8f) cerca = true;
        if (!cerca) break;
        p0 = nav.puntoLibre(AABB(Vec3(-1.5f, 0, 21.0f), Vec3(4.8f, 0, 29.5f)));
    }
    jug.reiniciar(p0, aleatorio(0, 360));
    jug.entradaExterna = false;
    jug.pose = PosePersona();
    jug.vista = cfg.vista;
    jug.modelo = personajes.buscar("jugador");
    eval.reiniciar((int)esc.zonas.size(), (int)esc.salidas.size());
    eval.dificultad = dif.nombre;
    eval.justificacionReunion = esc.justificacionReunion;
    perro.modelo = personajes.buscar("perro");
    perro.yaw = 0; perro.pose = PosePersona(); perro.tDecidir = 2; perro.festejo = false;
    pastor = Paseante();
    pastor.modelo = personajes.buscar("pastor");
    pastor.pose.escalaZancada = 0.56f;
    pastor.pos = nav.puntoHolgado(Vec3(4.0f, 0, 17.5f), 1); pastor.tDecidir = 1;
    tSesion = tFase = 0; tSismo = -1; acumulador = 0; polvo = 0; destello = 0;
    duracionExploracion = cfg.exploracion > 0 ? cfg.exploracion : aleatorio(35, 50);
    errRiesgoPrevio = zonasPrevias = salidasPrevias = 0;
    bloqueoAvisado = false;
    mensajes.clear();
    ruta.clear(); rutaPiloto.clear();
    audio.retumbo(0); audio.alarma(false); audio.sirenaLejana(0);
    pausa = false;
    const Sala* salaInicio = esc.salaEn(jug.pos);
    std::printf("[Sesión] dificultad=%s semilla=%u PGA=%.2fg bloqueo=%s exploración=%.0fs inicio=%s\n", dif.nombre, semillaActual, sismo.pga(),
                esc.bloqueo == 0 ? "puerta A" : "puerta B", duracionExploracion,
                salaInicio ? salaInicio->nombre.c_str() : "?");
    cambiarFase(F_EXPLORACION);
}

// Flechas fotoluminiscentes: siguen la ruta A* desde el centro del salón a cada
// puerta y desde cada puerta hasta el punto de reunión (por los caminos del parque)
void Simulador::trazarFlechas() {
    esc.flechas.clear();
    auto trazar = [&](const Vec3& a, const Vec3& b, float paso) {
        std::vector<Vec3> c;
        if (!nav.buscarCamino(a, b, c) || c.size() < 2) return;
        float resto = paso * 0.5f;
        for (size_t i = 1; i < c.size(); ++i) {
            Vec3 d = c[i] - c[i - 1];
            d.y = 0;
            float L = longitudXZ(d);
            if (L < 1e-3f) continue;
            float ang = std::atan2(d.z, d.x) * 180.0f / PI_F;
            for (float s = resto; s < L; s += paso) {
                Vec3 p = c[i - 1] + d * (s / L);
                esc.flechas.push_back({Vec3(p.x, 0.013f + (fisica.terreno ? fisica.terreno->altura(p.x, p.z) : 0.0f), p.z), ang});
            }
            resto = std::fmod(resto - L, paso);
            if (resto < 0) resto += paso;
        }
    };
    for (const auto& s : esc.salidas) {
        Vec3 interior = s.umbral.centro() + (s.dirCartel == 2 ? Vec3(0, 0, 1.2f) : Vec3(-1.2f, 0, 0));
        trazar(Vec3(1.0f, 0, 25.1f), Vec3(interior.x, 0, interior.z), 1.6f);
        trazar(s.exterior, esc.puntoReunion.centro(), 2.6f);
    }
}

void Simulador::cambiarFase(Fase f) {
    fase = f;
    tFase = 0;
    switch (f) {
    case F_EXPLORACION:
        eval.registrar(tSesion, "INICIO_SESION");
        mensaje("FASE 1: Reconoce las ZONAS SEGURAS y las SALIDAS del edificio", CELESTE);
        capturarRaton(true);
        break;
    case F_ALERTA:
        eval.tAlerta = tSesion;
        eval.registrar(tSesion, "ALERTA_SISMICA", "SASPe");
        agentes.alerta();
        audio.alarma(true);
        mensaje("¡ALERTA SÍSMICA! Ve a la ZONA SEGURA más cercana y agáchate [C]", ROJO);
        break;
    case F_SISMO:
        tSismo = 0;
        eval.tSismo = tSesion;
        eval.registrar(tSesion, "INICIO_SISMO", fmt("PGA %.2f g", sismo.pga()));
        esc.abrirPuertas();
        break;
    case F_EVACUACION:
        eval.tFinSismo = tSesion;
        eval.registrar(tSesion, "FIN_MOVIMIENTO_FUERTE");
        agentes.finSismo();
        audio.alarma(false);
        mensaje("El movimiento terminó: EVACÚA CAMINANDO hacia el PUNTO DE REUNIÓN", VERDE);
        break;
    case F_RESULTADOS:
        audio.alarma(false);
        audio.retumbo(0);
        audio.sirenaLejana(0);
        capturarRaton(false);
        tResultados = 0;
        break;
    default: break;
    }
}

void Simulador::mensaje(const std::string& t, const Vec3& c) {
    mensajes.push_back({t, 5.0f, c});
    if (tReloj - tUltimoAviso > 0.25f) {
        tUltimoAviso = tReloj;
        const bool rojo = c.x > 0.9f && c.y < 0.4f, verde = c.y > 0.8f && c.x < 0.5f, celeste = c.z > 0.9f && c.x < 0.6f;
        audio.ui(rojo ? Audio::UI_PELIGRO : (verde || celeste) ? Audio::UI_INFO : Audio::UI_ALERTA);
    }
    if (mensajes.size() > 3) mensajes.pop_front();
}

// Sonido 3D: la panorámica sale del ángulo entre la mirada y la fuente; la
// ganancia cae con la distancia (1/(1 + d/3)) y a través de muros se atenúa.
void Simulador::reproducir(const Sonido& s) {
    float pan = 0, gan = 1;
    if (s.posicional) {
        Vec3 d = s.pos - (jug.pos + Vec3(0, jug.alturaOjos, 0));
        float dist = longitud(d);
        float y = jug.yaw * PI_F / 180.0f;
        Vec3 der(std::cos(y), 0, std::sin(y));
        pan = dist > 0.2f ? limitar(punto(normalizar(Vec3(d.x, 0, d.z)), der), -1, 1) : 0.0f;
        gan = 1.0f / (1.0f + dist / 3.0f);
        if (dist > 1.0f && !nav.lineaVista(jug.pos, Vec3(s.pos.x, 0, s.pos.z), true)) gan *= 0.45f;
    }
    float f = s.fuerza * gan;
    switch (s.tipo) {
    case S_VIDRIO:   audio.vidrio(f, pan); break;
    case S_CRUJIDO:  audio.crujido(f, pan); break;
    case S_CHISPA:   audio.chispa(f, pan); break;
    case S_DERRUMBE: audio.derrumbe(f, pan); break;
    case S_ALARMA_AUTO: audio.alarmaAuto(std::min(1.0f, f * 2.0f), pan); break;
    case S_LADRIDO:        audio.ladrido(f, pan, 2, 0.0f); break;           // Rover
    case S_LADRIDO_GRANDE: audio.ladrido(f, pan, 3, 0.85f); break;          // Max
    case S_SILBATO:        audio.silbato(f, pan); break;
    case S_GEMIDO:         audio.gemido(f, pan); break;
    default:         audio.impacto(f, s.tipo == S_IMPACTO_FUERTE || s.tipo == S_LAMPARA, pan); break;
    }
}

// Rover espera desde el inicio en el punto de reunión: sentado, alterna sus propias
// animaciones (contento, mostrar, avergonzado...), se esconde (Hide) mientras tiembla
// y festeja (Congratulate) cuando el usuario llega.
void Simulador::actualizarPerro(float dt, float intens) {
    if (perro.modelo < 0) return;
    static const char* repertorio[] = {"Pleased", "Show", "ClickedOn", "Embarrassed", "_CharacterSucceeds", "Writing"};
    perro.pos = esc.puntoReunion.centro() + Vec3(1.3f, 0, -0.9f);
    perro.pos.y = fisica.terreno ? fisica.terreno->altura(perro.pos.x, perro.pos.z) : 0.0f;
    // mira hacia el salón o, si está cerca, hacia el usuario
    Vec3 hacia = Vec3(0, 0, 25.0f) - perro.pos;
    if (distanciaXZ(jug.pos, perro.pos) < 14.0f) hacia = jug.pos - perro.pos;
    float objetivo = std::atan2(hacia.x, hacia.z) * 180.0f / PI_F;
    float delta = std::fmod(objetivo - perro.yaw + 540.0f, 360.0f) - 180.0f;
    perro.yaw += delta * std::min(1.0f, dt * 2.0f);
    const bool temblando = (fase == F_ALERTA || fase == F_SISMO) || intens > 0.2f;
    if (temblando) perro.pose.clipLibre = -1;
    else {
        bool festejar = !perro.festejo && esc.enPuntoReunion(jug.pos);
        if (festejar) {
            perro.festejo = true;
            reproducir({S_LADRIDO, 0.9f, perro.pos + Vec3(0, 0.4f, 0)});
            perro.pose.clipLibre = personajes.clipPorNombre(perro.modelo, "Congratulate");
            perro.pose.tClip = 0;
        } else if (perro.pose.clipLibre >= 0) {
            perro.pose.tClip += dt;
            if (perro.pose.tClip >= personajes.duracionClip(perro.modelo, perro.pose.clipLibre)) {
                perro.pose.clipLibre = -1; perro.tDecidir = aleatorio(3.0f, 7.0f);
            }
        } else if ((perro.tDecidir -= dt) <= 0) {
            perro.pose.clipLibre = personajes.clipPorNombre(perro.modelo, repertorio[aleatorioEntero(0, 5)]);
            perro.pose.tClip = 0;
        }
    }
    // ladra de vez en cuando; mientras tiembla gime escondido
    tLadridoRover -= dt;
    if (tLadridoRover <= 0) {
        tLadridoRover = temblando ? aleatorio(2.5f, 4.5f) : aleatorio(14.0f, 28.0f);
        reproducir({temblando ? S_GEMIDO : S_LADRIDO, temblando ? 0.7f : 0.8f, perro.pos + Vec3(0, 0.4f, 0)});
    }
    perro.pose.avanzar(0.0f, 0.0f, temblando, dt);       // Idle de fondo, o Hide mientras tiembla
}

// Max: pasea por la plaza; con la alerta huye corriendo a campo abierto (los perros
// se asustan con el ruido y el movimiento) y espera; en la evacuación va al punto de
// reunión (corre si está lejos) y allí juega junto a Rover.
void Simulador::actualizarPastor(float dt, float intens) {
    if (pastor.modelo < 0) return;
    Paseante& p = pastor;
    const bool alarma = fase == F_ALERTA || fase == F_SISMO;
    const bool evacuar = fase == F_EVACUACION || fase == F_RESULTADOS;
    const Vec3 sitio = esc.puntoReunion.centro() + Vec3(-1.4f, 0, 0.9f);
    float vel = 1.15f;
    p.tDecidir -= dt;
    auto ir = [&](const Vec3& meta) { nav.buscarCamino(p.pos, meta, p.ruta); p.wp = 1; };
    if (alarma) {
        if (p.etapa != 1) {                         // se asusta y huye una vez, lejos del salón
            p.etapa = 1;
            ir(nav.puntoHolgado(nav.puntoLibre(AABB(Vec3(-12, 0, -2), Vec3(12, 0, 9))), 1));
        }
        vel = 3.2f;
    } else if (evacuar) {
        const bool usuarioAdentro = esc.dentroEdificio(jug.pos);
        const bool usuarioALSalvo = esc.enPuntoReunion(jug.pos);
        if (usuarioALSalvo || fase == F_RESULTADOS) {
            // ya llegaron: se queda en el punto de reunión y juega a ratos
            if (p.etapa != 4) { p.etapa = 4; p.ruta.clear(); p.tDecidir = 0; }
            float d = distanciaXZ(p.pos, sitio);
            if (d > 0.6f && (p.ruta.empty() || p.tDecidir <= 0)) { ir(sitio); p.tDecidir = 3; }
            vel = d > 6.0f ? 3.0f : 1.15f;
            if (d <= 0.6f) {
                p.ruta.clear();
                if (p.pose.clipLibre >= 0) {
                    p.pose.tClip += dt;
                    if (p.pose.tClip >= personajes.duracionClip(p.modelo, p.pose.clipLibre)) { p.pose.clipLibre = -1; p.tDecidir = aleatorio(4, 8); }
                } else if (p.tDecidir <= 0) {
                    p.pose.clipLibre = personajes.clipPorNombre(p.modelo, "jugar"); p.pose.tClip = 0;
                }
            }
        } else if (usuarioAdentro) {
            // te espera afuera de la puerta libre (la que indicó el docente, o la no bloqueada)
            p.etapa = 2;
            int k = agentes.salidaDocente;
            if (k < 0) k = esc.idxBloqueo.empty() ? (distanciaXZ(jug.pos, esc.salidas[0].exterior) < distanciaXZ(jug.pos, esc.salidas[1].exterior) ? 0 : 1)
                                                  : 1 - esc.bloqueo;
            const Salida& s = esc.salidas[k];
            Vec3 afuera = s.exterior - s.umbral.centro(); afuera.y = 0;
            afuera = longitudXZ(afuera) > 1e-3f ? normalizar(afuera) : Vec3(0, 0, -1);
            Vec3 espera = nav.puntoHolgado(s.exterior + afuera * 2.2f, 1);
            float d = distanciaXZ(p.pos, espera);
            if (d > 0.5f && (p.ruta.empty() || p.wp >= p.ruta.size() || p.tDecidir <= 0)) { ir(espera); p.tDecidir = 2; }
            vel = d > 5.0f ? 3.0f : 1.15f;
            if (d <= 0.5f) {                        // sentado mirando la puerta, te llama ladrando
                p.ruta.clear();
                if (aleatorio(0, 1) < dt * 0.15f) reproducir({S_LADRIDO_GRANDE, 0.9f, p.pos + Vec3(0, 0.5f, 0)});
                Vec3 h = s.umbral.centro() - p.pos;
                float objetivo = std::atan2(h.x, h.z) * 180.0f / PI_F;
                p.yaw += (std::fmod(objetivo - p.yaw + 540.0f, 360.0f) - 180.0f) * std::min(1.0f, dt * 3.0f);
            }
        } else {
            // saliste: va contigo, a tu lado, hasta el punto de reunión (te recibe ladrando)
            if (p.etapa == 2) reproducir({S_LADRIDO_GRANDE, 1.0f, p.pos + Vec3(0, 0.5f, 0)});
            p.etapa = 3;
            Vec3 d = jug.pos - p.pos; d.y = 0;
            float dd = longitudXZ(d);
            if (dd > 1.6f && p.tDecidir <= 0) {
                Vec3 lado(-std::cos(jug.yaw * PI_F / 180.0f), 0, -std::sin(jug.yaw * PI_F / 180.0f));
                ir(nav.puntoHolgado(jug.pos + lado * 1.0f, 0)); p.tDecidir = 0.4f;
            } else if (dd <= 1.2f) p.ruta.clear();
            vel = dd > 4.0f ? 3.0f : 1.4f;
        }
    } else if (p.tDecidir <= 0 && p.wp >= p.ruta.size()) {   // paseo tranquilo por la plaza
        p.tDecidir = aleatorio(3, 7);
        ir(nav.puntoHolgado(nav.puntoLibre(AABB(Vec3(-9, 0, 9), Vec3(9, 0, 18.6f))), 1));
    }
    if (intens > 0.25f && !alarma) vel = std::max(vel, 2.5f);   // réplica: se inquieta
    Vec3 antes = p.pos;
    if (p.wp < p.ruta.size()) {
        Vec3 d = p.ruta[p.wp] - p.pos; d.y = 0;
        if (longitudXZ(d) < 0.35f) ++p.wp;
        else {
            Vec3 dir = normalizar(d);
            p.pos += dir * (vel * dt);
            float objetivo = std::atan2(dir.x, dir.z) * 180.0f / PI_F;
            float delta = std::fmod(objetivo - p.yaw + 540.0f, 360.0f) - 180.0f;
            p.yaw += delta * std::min(1.0f, dt * 5.0f);
            p.pose.clipLibre = -1;
        }
    }
    fisica.colisionCirculo(p.pos, 0.3f, 0.7f, p.pos.y, 0.3f);
    {   // el cuerpo del perro es largo: cabeza y cadera tampoco atraviesan nada
        float y = p.yaw * PI_F / 180.0f;
        Vec3 fr(std::sin(y), 0, std::cos(y));
        fisica.contenerCuerpo(p.pos, fr, 0.7f, 0.42f, false, 0.3f, 0.3f);
        fisica.contenerCuerpo(p.pos, fr * -1.0f, 0.7f, 0.38f, false, 0.3f, 0.3f);
        fisica.colisionCirculo(p.pos, 0.3f, 0.7f, p.pos.y, 0.3f);
    }
    p.pos.y = fisica.terreno ? fisica.terreno->altura(p.pos.x, p.pos.z) : 0.0f;
    float rec = distanciaXZ(p.pos, antes);
    p.pose.avanzar(rec, dt > 0 ? rec / dt : 0.0f, false, dt);
}

// Suelo bajo los pies: vidrios rotos, muebles o escombros (si está encima de un cuerpo),
// la baldosa del salón, el material del parque (césped, tierra, arena, puente) o el
// concreto de la plaza, las veredas y el estacionamiento
int Simulador::superficieEn(const Vec3& p) const {
    if (esc.factorPiso(p) < 1) return Audio::SUP_VIDRIO;
    const float suelo = fisica.terreno ? fisica.terreno->altura(p.x, p.z) : 0.0f;
    if (p.y > suelo + 0.08f)
        for (const auto& b : fisica.cuerpos) {
            if (!b.activo) continue;
            AABB c = b.caja();
            if (!c.inflado(0.1f).contieneXZ(p) || std::fabs(c.max.y - p.y) > 0.12f) continue;
            const bool madera = b.tipo == T_MESA || b.tipo == T_PUPITRE || b.tipo == T_ESTANTE ||
                                b.tipo == T_MOSTRADOR || b.tipo == T_BANCA || b.tipo == T_CAJA;
            return madera ? Audio::SUP_MADERA : Audio::SUP_ESCOMBROS;
        }
    if (esc.dentroEdificio(p)) return Audio::SUP_BALDOSA;
    switch (esc.terreno.materialEn(p.x, p.z)) {
    case 'c': case 'w': return Audio::SUP_CESPED;
    case 't': return Audio::SUP_TIERRA;
    case 'r': return Audio::SUP_ARENA;
    case 'm': return Audio::SUP_MADERA;
    default:  return Audio::SUP_CONCRETO;            // líneas, asfalto y fuera del parque
    }
}

// Daño al usuario: golpes, caídas y descargas. Con salud 0 el ejercicio termina.
void Simulador::danio(float cantidad, const std::string& causa) {
    if (fase != F_SISMO && fase != F_EVACUACION && fase != F_ALERTA) return;
    jug.salud = std::max(0.0f, jug.salud - cantidad * dif.danio);
    destello = std::max(destello, limitar(cantidad / 30.0f, 0.3f, 1.0f));
    if (jug.salud <= 0 && !eval.herido) {
        eval.herido = true;
        eval.salud = 0;
        eval.registrar(tSesion, "HERIDO", causa);
        mensaje("Quedaste herido (" + causa + "). Los brigadistas te rescatan.", ROJO);
        eval.finalizar(tSesion, false, semillaActual, sismo.pga(), esc.bloqueo, nav.replanificaciones,
                       agentes.aSalvo(), (int)agentes.agentes.size());
        cambiarFase(F_RESULTADOS);
    }
}

// En el navegador, Esc suelta el ratón sin que el juego reciba la tecla:
// si eso ocurre en plena partida, se pausa como con P.
void Simulador::ratonPerdido() {
    if (!ratonCapturado || !sesionActiva() || pausa) return;
    pausa = true;
    capturarRaton(false);
    audio.retumbo(0);
    eval.registrar(tSesion, "PAUSA");
}

// ---------------------------------------------------------------------
//  Pantalla táctil
// ---------------------------------------------------------------------
void Simulador::activarTactil(int alto) {
    tactil = true;
    altoPantalla = alto;
    HUD::sinTeclas = true;
}

void Simulador::tactilMover(float x, float y, bool correr) {
    jug.palancaX = limitar(x, -1, 1);
    jug.palancaY = limitar(y, -1, 1);
    jug.correrTactil = correr;
}

void Simulador::tactilMirar(float dx, float dy) {
    if (!pausa && sesionActiva() && !piloto) jug.raton(dx, dy);
}

void Simulador::tactilTecla(int tecla) { teclado(tecla, GLFW_PRESS); }

void Simulador::tactilToque(float x, float y) {
    if (fase != F_MENU) return;
    float W, H;
    medidasHud(W, H);
    const float px = x * W, py = (1.0f - y) * H;
    for (int k = 0; k < 3; ++k) {
        const AABB b = botonDificultad(k, W, H);
        if (px >= b.min.x && px <= b.max.x && py >= b.min.y - 14 && py <= b.max.y + 14) {
            cfg.dificultad = k;
            audio.ui(Audio::UI_CLIC);
        }
    }
}

int Simulador::estadoTactil() const {
    return (int)fase | (pausa ? 16 : 0) | (jug.agachado ? 32 : 0) | (minimapa ? 64 : 0) | (mostrarRuta ? 128 : 0) |
           (verDetalles ? 256 : 0) | (sesionActiva() ? 512 : 0) | (fase == F_EXPLORACION ? 1024 : 0) |
           (fase == F_MENU ? 2048 : 0) | (fase == F_RESULTADOS ? 4096 : 0);
}

void Simulador::medidasHud(float& W, float& H) const {
    W = (float)anchoFb; H = (float)altoFb;
    if (!tactil) return;
    // en el celular la interfaz se diseña con un alto y un ancho mínimos y se escala a la pantalla
    const bool tarjeta = fase == F_MENU || fase == F_RESULTADOS;
    const float aspecto = W / std::max(1.0f, H);
    H = std::max((float)altoPantalla, tarjeta ? 700.0f : 520.0f);
    H = std::max(H, (tarjeta ? 900.0f : 860.0f) / aspecto);
    W = H * aspecto;
}

float Simulador::altoHud() const { float W, H; medidasHud(W, H); return H; }

// botón de dificultad k del menú (x, y desde abajo a la izquierda)
AABB Simulador::botonDificultad(int k, float W, float H) {
    const float bw = 230, bh = 58, sep = 26, yb = H * 0.30f;
    const float x = W / 2 - (3 * bw + 2 * sep) / 2 + k * (bw + sep);
    return AABB(Vec3(x, yb, 0), Vec3(x + bw, yb + bh, 0));
}

void Simulador::capturarRaton(bool si) {
    ratonCapturado = si;
    if (tactil) return;                    // sin ratón que bloquear
    glfwSetInputMode(ventana, GLFW_CURSOR, si ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    primerRaton = true;
}

// ---------------------------------------------------------------------
//  Bucle principal
// ---------------------------------------------------------------------
void Simulador::ejecutar() {
    anterior = std::chrono::high_resolution_clock::now();
    while (!glfwWindowShouldClose(ventana)) cuadro();
}

// Un fotograma: entrada, simulación y dibujo. En la web lo llama el navegador
// (emscripten_set_main_loop) en lugar del bucle de ejecutar().
void Simulador::cuadro() {
    {
        auto ahora = std::chrono::high_resolution_clock::now();
        float dt = std::chrono::duration<float>(ahora - anterior).count();
        anterior = ahora;
        if (dt > 0.1f) dt = 0.1f;
        msFrame = dt * 1000.0f;
        fpsSuave += ((dt > 0 ? 1.0f / dt : 60.0f) - fpsSuave) * 0.05f;
        if (cfg.capturaCada > 0) dt = 1.0f / 30.0f;      // grabación determinista a 30 fps

        glfwPollEvents();
        actualizar(dt);
        rend.reiniciarContadores();
        dibujar();

        if (sesionActiva() && !pausa)
            eval.medir({tSesion, msFrame, msFisica, rend.triangulos, rend.llamadas,
                        (int)fisica.cuerpos.size(), fisica.cuerposDespiertos()});
        if (cfg.capturaCada > 0) {
            tCaptura += dt;
            if (tCaptura >= cfg.capturaCada) {
                tCaptura = 0;
                std::filesystem::create_directories("resultados/capturas");
                char nombre[96];
                std::snprintf(nombre, sizeof(nombre), "resultados/capturas/captura_%03d.png", capturas++);
                guardarCaptura(nombre);
            }
        }
        glfwSwapBuffers(ventana);
        if (cfg.salirAlTerminar && fase == F_RESULTADOS && tResultados > 2.5f) glfwSetWindowShouldClose(ventana, 1);
    }
}

void Simulador::cambiarTamano(int ancho, int alto) {
#ifdef __EMSCRIPTEN__
    // directo al lienzo: GLFW lo fuerza al tamaño de la pantalla si hay pantalla completa
    emscripten_set_canvas_element_size("#canvas", ancho, alto);
    anchoFb = ancho; altoFb = alto;
#else
    glfwSetWindowSize(ventana, ancho, alto);
    glfwGetFramebufferSize(ventana, &anchoFb, &altoFb);
#endif
}

void Simulador::actualizar(float dt) {
    tReloj += dt;
    for (auto& m : mensajes) m.t -= dt;
    while (!mensajes.empty() && mensajes.front().t <= 0) mensajes.pop_front();
    destello = std::max(0.0f, destello - dt * 1.5f);
    if (fase == F_RESULTADOS) {
        tResultados += dt;
        int estrellas = eval.puntaje >= 85 ? 3 : eval.puntaje >= 65 ? 2 : eval.puntaje >= 40 ? 1 : 0;
        if (!eval.completado) estrellas = std::min(estrellas, 1);
        if (estrellasSonadas < estrellas && tResultados > 0.3f + 0.35f * estrellasSonadas) audio.estrella(estrellasSonadas++);
        if (!fanfarria && tResultados > 0.4f + 0.35f * estrellas) { fanfarria = true; audio.ui(eval.completado ? Audio::UI_EXITO : Audio::UI_FRACASO); }
        audio.ambiente(0.25f, 0, true);
        return;
    }
    if (fase == F_MENU) {
        audio.ambiente(0.5f, 0, true);               // el parque de fondo: viento y pájaros
        // escena de fondo: los agentes deambulan
        agentes.posJugador = Vec3(-100, 0, -100);
        agentes.actualizar(dt, 0, esc, nav, fisica, false, ocupacion);
        actualizarPerro(dt, 0);
        actualizarPastor(dt, 0);
        return;
    }
    if (pausa) return;
    pasoSimulacion(dt);
}

void Simulador::pasoSimulacion(float dt) {
    tSesion += dt;
    tFase += dt;

    // ---------------- física con paso fijo (desacoplada del dibujo) ----------------
    auto t0 = std::chrono::high_resolution_clock::now();
    acumulador += dt;
    int pasos = 0;
    Vec3 aSuelo;
    while (acumulador >= fisica.dt && pasos < 8) {
        aSuelo = (tSismo >= 0) ? sismo.aceleracion(tSismo) : Vec3();
        if (tReplica >= 0) aSuelo += replica.aceleracion(tReplica);
        fisica.paso(aSuelo);
        esc.pasoFisico(fisica.dt, aSuelo);
        if (tSismo >= 0) tSismo += fisica.dt;
        if (tReplica >= 0) tReplica += fisica.dt;
        acumulador -= fisica.dt;
        ++pasos;
    }
    if (pasos == 8) acumulador = 0;
    msFisica = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();

    float intens = tSismo >= 0 ? sismo.intensidad(tSismo) : 0.0f;
    bool sismoActivo = tSismo >= 0 && !sismo.terminado(tSismo);
    bool enReplica = tReplica >= 0 && !replica.terminado(tReplica);
    float intensReplica = enReplica ? replica.intensidad(tReplica) * std::sqrt(dif.replica) : 0.0f;
    bool protegido = esc.zonaSeguraEn(jug.pos) >= 0;

    esc.procesarEventos(fisica);
    float aG = longitudXZ(aSuelo) / GRAV;
    if (enReplica && !sismoActivo)
        esc.actualizar(dt, tReplica, true, intensReplica, aG, replica.pga(), fisica, jug.pos, protegido);
    else
        esc.actualizar(dt, tSismo, sismoActivo, intens, aG, sismo.pga(), fisica, jug.pos, protegido);
    intens = std::max(intens, intensReplica);
    for (const auto& s : esc.sonidos) reproducir(s);
    esc.sonidos.clear();
    audio.retumbo(intens);
    {   // ambiente: afuera viento y pájaros (callan con el sismo y vuelven ~20 s después);
        // adentro el zumbido de los fluorescentes, que se corta si se va la luz
        const bool adentro = esc.dentroEdificio(jug.pos);
        const bool calma = intens < 0.05f && (tSismo < 0 || (sismo.terminado(tSismo) && tFase > 20.0f) || fase == F_EXPLORACION);
        audio.ambiente(adentro ? 0.2f : (intens > 0.05f ? 0.5f : 0.9f), adentro && !esc.corteEnergia ? 1.0f : 0.0f, calma);
        // latido con poca salud
        if (jug.salud < 35 && sesionActiva()) {
            tLatido -= dt;
            if (tLatido <= 0) { tLatido = 0.55f + jug.salud / 60.0f; audio.latido(0.9f - jug.salud / 70.0f); }
        }
        // Max ladra: asustado con la alerta y el sismo; al verte salir, y de vez en cuando
        if (pastor.modelo >= 0) {
            tLadrido -= dt;
            const bool asustado = fase == F_ALERTA || fase == F_SISMO || intens > 0.25f;
            if (tLadrido <= 0) {
                tLadrido = asustado ? aleatorio(1.2f, 2.6f) : aleatorio(9.0f, 18.0f);
                reproducir({S_LADRIDO_GRANDE, asustado ? 1.0f : 0.6f, pastor.pos + Vec3(0, 0.5f, 0)});
            }
        }
    }
    {   // reverberación según el ambiente y sirenas de emergencia que se acercan tras el sismo
        const Sala* sl = esc.salaEn(jug.pos);
        float rv = (sl && sl->nombre == "Aula") ? 0.40f : 0.06f;
        audio.reverberacion(rv);
        audio.sirenaLejana(fase == F_EVACUACION ? limitar((tFase - 6.0f) / 20.0f, 0, 1) * (esc.dentroEdificio(jug.pos) ? 0.5f : 1.0f) : 0.0f);
    }
    // la estructura cruje mientras tiembla
    if (intens > 0.2f && aleatorio(0, 1) < dt * 1.6f * intens)
        audio.crujido(aleatorio(0.3f, 0.8f) * intens, aleatorio(-0.8f, 0.8f));
    float polvoMin = (fase == F_EVACUACION && esc.dentroEdificio(jug.pos)) ? dif.polvoResidual : 0.0f;
    float polvoObj = std::max(polvoMin, std::min(0.55f, intens * 0.7f));
    polvo += (polvoObj - polvo) * std::min(1.0f, dt * (polvoObj > polvo ? 0.6f : 0.05f));

    // ---------------- navegación: obstáculos dinámicos ----------------
    tNav += dt;
    bool navCambio = false;
    if (tNav > 0.5f) {
        tNav = 0;
        navCambio = nav.actualizarDinamico(fisica, 0.18f);
        if (navCambio) nav.calcularCampo(esc.puntoReunion);
    }
    agentes.posJugador = jug.pos;
    agentes.actualizar(dt, intens, esc, nav, fisica, navCambio, ocupacion);
    if (!agentes.avisos.empty())                            // el docente toca el silbato al indicar la salida
        for (const auto& a : agentes.agentes) if (a.docente) reproducir({S_SILBATO, 1.0f, a.pos + Vec3(0, 1.6f, 0)});
    for (const auto& m : agentes.avisos) {                 // decisiones del docente
        mensaje(m, AMARILLO);
        eval.registrar(tSesion, "DECISION_DOCENTE", m);
    }
    agentes.avisos.clear();

    // ---------------- avatar ----------------
    if (piloto) { pilotoAutomatico(dt); eval.modoDemo = true; }
    jug.entradaExterna = piloto;
    int toque = jug.actualizar(ventana, dt, fisica, intens, aSuelo, true, dif.empuje, dif.probTropiezo,
                               esc.factorPiso(jug.pos));
    tAvisoPuerta -= dt;
    if (jug.seMovio && tAvisoPuerta <= 0 && esc.puertaCerradaEn(jug.pos) >= 0) {
        tAvisoPuerta = 6.0f;
        mensaje("Puerta cerrada: se abre cuando empiece el sismo", AMARILLO);
    }
    if (jug.tropezoAhora) {
        ++eval.tropiezos;
        eval.registrar(tSesion, "PIERDE_EQUILIBRIO", jug.enSuelo ? "al caminar con el suelo en movimiento" : "al aterrizar");
        mensaje("¡Perdiste el equilibrio! Agáchate [C] mientras tiemble", NARANJA);
        audio.impacto(0.6f, false, 0);
        danio(4.0f, "caída");
    }
    if (jug.saltos != saltosOidos) {                     // salto: impulso en el suelo + aire
        saltosOidos = jug.saltos;
        audio.paso(0.6f, 0, superficieEn(jug.pos), true);
        audio.salto(0.8f);
    }
    if (jug.aterrizoAhora) audio.paso(0.9f, 0, superficieEn(jug.pos), true);
    // pasos: uno por cada medio ciclo de la marcha, con el sonido del suelo que se pisa
    if (jug.enSuelo && jug.pose.marcha > 0.15f) {
        float f0 = faseZancada, f1 = jug.pose.fase;
        if ((f0 < PI_F && f1 >= PI_F) || f1 < f0)
            audio.paso(jug.corriendo ? 0.85f : 0.5f, 0, superficieEn(jug.pos), jug.corriendo);
    }
    faseZancada = jug.pose.fase;
    eval.saltos = jug.saltos;
    // vidrios y cable eléctrico
    if (esc.factorPiso(jug.pos) < 1 && !eval.pisoVidrios && (fase == F_SISMO || fase == F_EVACUACION)) {
        eval.pisoVidrios = true;
        eval.registrar(tSesion, "PISA_VIDRIOS");
        mensaje("Vidrios rotos: avanzas más lento", NARANJA);
    }
    tAvisoCable -= dt;
    if (esc.enCable(jug.pos) && jug.enSuelo) {
        danio(30.0f * dt, "descarga eléctrica");
        if (tAvisoCable <= 0) {
            tAvisoCable = 1.5f;
            ++eval.descargas;
            eval.registrar(tSesion, "DESCARGA_ELECTRICA", "tocó el cable caído");
            mensaje("¡Descarga eléctrica! Aléjate del cable", ROJO);
            audio.chispa(1.0f, 0);
        }
    }
    eval.salud = jug.salud;
    if (fase == F_RESULTADOS) return;
    // postes de luz: desde el sismo hasta el final de la evacuación pueden ceder
    if (tSismo >= 0 && (fase == F_SISMO || fase == F_EVACUACION)) esc.pasoPostes(dt, intens, fisica, jug.pos);
    if (esc.postesRecostados != recostadosVistos) {        // un poste quedó apoyado: nuevo obstáculo fijo
        recostadosVistos = esc.postesRecostados;
        std::vector<AABB> solidos = fisica.estaticos;
        solidos.insert(solidos.end(), fisica.obstaculosPersonas.begin(), fisica.obstaculosPersonas.end());
        nav.construir(solidos, 0.25f);
        nav.penalizarPeligros(esc, 2.0f);
        nav.actualizarDinamico(fisica, 0.18f);
        nav.calcularCampo(esc.puntoReunion);
        rutaPiloto.clear();
        for (auto& a : agentes.agentes) if (a.estado == AG_EVACUACION) { a.camino.clear(); a.tDecidir = 0; }
    }
    if (esc.posteAvisando >= 0) {
        const auto& p = esc.postes[esc.posteAvisando];
        if (!esc.dentroEdificio(jug.pos) && distanciaXZ(jug.pos, p.base) < p.altura + 1.5f) {   // te puede alcanzar
            mensaje("¡Un poste cruje y se va a caer! Aléjate", NARANJA);
            eval.registrar(tSesion, "POSTE_CRUJE", "cerca del usuario");
        }
        esc.posteAvisando = -1;
    }
    for (size_t i = 0; i < agentes.agentes.size() && i < 5; ++i) {
        Agente& a = agentes.agentes[i];
        if (esc.posteGolpea(a.pos, a.agachado ? 0.95f : 1.7f, 2u << i)) {
            a.pose.tCaida = 0;                                // lo derriba
            mensaje("¡Un poste golpeó a " + a.nombre + "!", NARANJA);
            eval.registrar(tSesion, "POSTE_GOLPEA_OCUPANTE", a.nombre);
        }
    }
    // postes de luz que caen sobre el usuario
    if (esc.posteGolpea(jug.pos, jug.alturaOjos + 0.1f, 1u)) {
        ++eval.golpesPoste;
        eval.registrar(tSesion, "GOLPEADO", "poste de luz");
        mensaje("¡Te alcanzó un poste de luz al caer!", ROJO);
        audio.impacto(1.0f, true, 0);
        danio(35.0f, "poste de luz");
        if (fase == F_RESULTADOS) return;
    }
    // radios de caída exteriores: postes, árboles, fachada y cable
    if (fase == F_EVACUACION && !esc.dentroEdificio(jug.pos) && !esc.enPuntoReunion(jug.pos)) {
        int tipo;
        if (esc.distanciaPeligro(jug.pos, &tipo) < 0) {
            eval.tPeligroExterior += dt;
            tAvisoPeligro -= dt;
            if (tAvisoPeligro <= 0) {
                tAvisoPeligro = 8.0f;
                eval.registrar(tSesion, "ZONA_PELIGRO_EXTERIOR", esc.nombrePeligro(tipo));
                mensaje(std::string("Estás en el radio de caída de ") + esc.nombrePeligro(tipo) + ": aléjate", NARANJA);
            }
        }
    }
    if (esc.enPuntoReunion(jug.pos) && !reunionExplicada && fase == F_EVACUACION) {
        reunionExplicada = true;
        mensaje(esc.justificacionReunion, VERDE);
    }
    actualizarPerro(dt, intens);
    actualizarPastor(dt, intens);
    // las personas no se atraviesan: separación avatar–agentes
    for (auto& a : agentes.agentes) {
        Vec3 d = a.pos - jug.pos;
        d.y = 0;
        float dd = longitudXZ(d), minimo = 0.24f + jug.radio;
        if (dd < minimo) {
            Vec3 n = dd > 1e-4f ? d / dd : Vec3(1, 0, 0);
            a.pos += n * ((minimo - dd) * 0.8f);
            jug.pos -= n * ((minimo - dd) * 0.2f);
            fisica.colisionCirculo(a.pos, 0.22f, a.agachado ? 0.95f : 1.7f, a.pos.y, TREPABLE);
            fisica.colisionCirculo(jug.pos, jug.radio, jug.alturaOjos + 0.1f, jug.pos.y, 0.3f);
        }
    }
    if (toque >= 0 && (fase == F_SISMO || fase == F_EVACUACION))
        eval.contacto(tSesion, nombreTipo(fisica.cuerpos[toque].tipo));
    // objetos que caen sobre el usuario
    for (const auto& b : fisica.cuerpos) {
        if (!b.activo || b.vel.y > -2.0f) continue;
        AABB c = b.caja();
        float cx = limitar(jug.pos.x, c.min.x, c.max.x), cz = limitar(jug.pos.z, c.min.z, c.max.z);
        float dx = jug.pos.x - cx, dz = jug.pos.z - cz;
        if (dx * dx + dz * dz < jug.radio * jug.radio && c.min.y < jug.pos.y + jug.alturaOjos + 0.15f && c.max.y > jug.pos.y + 0.3f) {
            if (eval.golpes == 0 || destello < 0.3f) {
                eval.golpe(tSesion, nombreTipo(b.tipo));
                destello = 1.0f;
                audio.impacto(0.9f, true, 0);
                mensaje(std::string("¡Te golpeó un(a) ") + nombreTipo(b.tipo) + "!", ROJO);
                // daño ∝ cantidad de movimiento del objeto (agachado se protege la cabeza)
                float d = limitar(8.0f + b.masa * std::fabs(b.vel.y) * 0.35f, 8.0f, 45.0f);
                if (jug.agachado) d *= 0.6f;
                danio(d, std::string("golpe de ") + nombreTipo(b.tipo));
                if (fase == F_RESULTADOS) return;
            }
        }
    }

    // ---------------- evaluación ----------------
    eval.actualizar(tSesion, dt, fase, jug, esc, fisica, nav, intens);
    if ((int)eval.zonasVistas.size() > zonasPrevias) {
        zonasPrevias = (int)eval.zonasVistas.size();
        mensaje("Zona segura reconocida (" + std::to_string(zonasPrevias) + "/" + std::to_string(eval.totalZonas) + ")", VERDE);
    }
    if ((int)eval.salidasVistas.size() > salidasPrevias) {
        salidasPrevias = (int)eval.salidasVistas.size();
        mensaje("Salida reconocida (" + std::to_string(salidasPrevias) + "/" + std::to_string(eval.totalSalidas) + ")", VERDE);
    }
    if (eval.errRiesgo > errRiesgoPrevio) {
        errRiesgoPrevio = eval.errRiesgo;
        mensaje("Peligro: " + eval.eventos.back().detalle, NARANJA);
    }
    if (eval.vioBloqueo && !bloqueoAvisado) {
        bloqueoAvisado = true;
        mensaje("Ruta bloqueada por escombros: busca otra salida", NARANJA);
    }

    // ruta sugerida (ayuda opcional, queda registrada)
    if (mostrarRuta) {
        tRuta -= dt;
        if (tRuta <= 0) { tRuta = 1.0f; nav.buscarCamino(jug.pos, esc.puntoReunion.centro(), ruta); }
    }

    // ---------------- transiciones de fase ----------------
    switch (fase) {
    case F_EXPLORACION: if (tFase >= duracionExploracion) cambiarFase(F_ALERTA); break;
    case F_ALERTA:      if (tFase >= 4.0f) cambiarFase(F_SISMO); break;
    case F_SISMO:
        if (tSismo > 6.0f) audio.alarma(false);
        if (sismo.movimientoFuerteTerminado(tSismo)) cambiarFase(F_EVACUACION);
        break;
    case F_EVACUACION:
        if (dif.replica > 0 && !replicaHecha && tFase >= inicioReplica) {
            replicaHecha = true;
            tReplica = 0;
            esc.iniciarReplica();
            eval.registrar(tSesion, "REPLICA", fmt("PGA %.2f g", replica.pga()));
            mensaje("¡RÉPLICA! Lejos de postes y árboles, agáchate [C] o sigue al punto de reunión", ROJO);
        }
        if (enReplica && intensReplica > 0.15f) {
            eval.tReplicaFuerte += dt;
            // protegido: en el punto de reunión, o agachado fuera de todo radio de caída
            bool seguro = esc.enPuntoReunion(jug.pos) ||
                          (!esc.dentroEdificio(jug.pos) && esc.distanciaPeligro(jug.pos) >= 0 && jug.agachado);
            if (seguro) eval.tReplicaProtegido += dt;
        }
        if (esc.enPuntoReunion(jug.pos)) {
            eval.finalizar(tSesion, true, semillaActual, sismo.pga(), esc.bloqueo, nav.replanificaciones,
                           agentes.aSalvo(), (int)agentes.agentes.size());
            cambiarFase(F_RESULTADOS);
        } else if (tFase > dif.limiteEvacuacion) {
            eval.finalizar(tSesion, false, semillaActual, sismo.pga(), esc.bloqueo, nav.replanificaciones,
                           agentes.aSalvo(), (int)agentes.agentes.size());
            cambiarFase(F_RESULTADOS);
        }
        break;
    default: break;
    }
}

// Modo demostración: el avatar sigue el protocolo (útil para exponer el prototipo)
void Simulador::pilotoAutomatico(float dt) {
    jug.dirExterna = Vec3();
    Vec3 meta;
    bool moverse = false;
    if (fase == F_EXPLORACION) {
        jug.yaw += 30.0f * dt;
        if (jug.yaw > 360) jug.yaw -= 360;
        jug.pitch += (2.0f - jug.pitch) * dt;
        return;
    }
    if (fase == F_ALERTA || fase == F_SISMO) {
        if (esc.zonaSeguraEn(jug.pos) >= 0) {           // protegido: agachado, observa el entorno
            jug.agachado = true;
            jug.yaw += 12.0f * dt;
            jug.pitch += (5.0f - jug.pitch) * dt;
            return;
        }
        const Sala* s = esc.salaEn(jug.pos);
        float dmin = 1e9f;
        for (const auto& z : esc.zonas) {
            float d = distanciaXZ(jug.pos, z.area.centro()) + ((s && z.sala != s->nombre) ? 6.0f : 0.0f);
            if (d < dmin) { dmin = d; meta = z.area.centro(); }
        }
        moverse = true;
    } else if (fase == F_EVACUACION) {
        jug.agachado = false;
        meta = esc.puntoReunion.centro();
        moverse = true;
    }
    if (!moverse) return;
    tPiloto -= dt;
    if (tPiloto <= 0 || rutaPiloto.empty()) {
        tPiloto = 1.0f;
        nav.buscarCamino(jug.pos, Vec3(meta.x, 0, meta.z), rutaPiloto);
        wpPiloto = rutaPiloto.size() > 1 ? 1 : 0;
    }
    // obstáculos: salta los montones bajos y la viga caída
    if (fase == F_EVACUACION) {
        Vec3 fw = jug.adelante(); fw.y = 0; fw = normalizar(fw);
        for (const auto& b : fisica.cuerpos) {
            if (!b.activo) continue;
            AABB c = b.caja();
            Vec3 pr = jug.pos + fw * 0.55f;
            if (!c.inflado(0.25f).contieneXZ(pr)) continue;
            if (c.max.y > jug.pos.y + 0.3f && c.max.y < jug.pos.y + 0.85f && jug.enSuelo) jug.saltar();
        }
    }
    if (wpPiloto < rutaPiloto.size()) {
        Vec3 d = rutaPiloto[wpPiloto] - jug.pos;
        d.y = 0;
        if (longitudXZ(d) < 0.3f) ++wpPiloto;
        else {
            jug.dirExterna = normalizar(d);
            float objetivo = std::atan2(d.x, -d.z) * 180.0f / PI_F;
            float delta = std::fmod(objetivo - jug.yaw + 540.0f, 360.0f) - 180.0f;
            jug.yaw += delta * std::min(1.0f, dt * 4.0f);
            jug.pitch += (-8.0f - jug.pitch) * dt * 2.0f;
        }
    }
}

// ---------------------------------------------------------------------
//  Dibujo 3D
// ---------------------------------------------------------------------
void Simulador::dibujar() {
    glViewport(0, 0, anchoFb, altoFb);
    glClearColor(0.62f, 0.77f, 0.92f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_MULTISAMPLE);

    // cámara
    Vec3 ojo, obj;
    bool conTecho = true;
    if (fase == F_MENU) {                       // vista aérea en corte (sin techo)
        float a = tReloj * 0.05f;
        ojo = Vec3(std::cos(a) * 34, 26, 9 + std::sin(a) * 34);
        obj = Vec3(0, 0, 9);
        conTecho = false;
    } else if (fase == F_RESULTADOS) {
        float a = tResultados * 0.05f;
        ojo = Vec3(std::cos(a) * 36, 28, 8 + std::sin(a) * 36);
        obj = Vec3(0, 0, 8);
        conTecho = false;
    } else {
        jug.camara(fisica, ojo, obj, esc.hojasCerradas(fisica));
    }
    // temblor: el edificio se desplaza u(t) y la cámara lo sigue con retraso (inercia)
    Vec3 dVis, temblor;
    if (tSismo >= 0 && sesionActiva()) {
        dVis = sismo.desplazamiento(tSismo) * 2.0f;
        float in = sismo.intensidad(tSismo);
        if (tReplica >= 0) { dVis += replica.desplazamiento(tReplica) * 2.0f; in = std::max(in, replica.intensidad(tReplica) * 0.7f); }
        temblor = Vec3(std::sin(tReloj * 31.0f) + 0.5f * std::sin(tReloj * 53.0f),
                       std::sin(tReloj * 23.0f + 1.0f) * 0.6f,
                       std::sin(tReloj * 37.0f + 2.0f)) * (0.03f * in);
    }
    Vec3 ojoW = ojo + dVis * 0.35f, objW = obj + dVis * 0.35f + temblor;

    // ---- pasada de sombras: profundidad vista desde el sol alrededor del usuario ----
    const Vec3 dirSol = normalizar(Vec3(-0.45f, -1.0f, -0.3f));
    if (rend.sombrasListas()) {
        Vec3 centro = sesionActiva() ? Vec3(jug.pos.x, 0, jug.pos.z) : Vec3(0, 0, 8);
        rend.comenzarSombra(centro, dirSol, sesionActiva() ? 28.0f : 34.0f);
        esc.dibujarOpacos(rend, fisica, true);
        agentes.dibujar(rend);
        if (perro.modelo >= 0) personajes.dibujar(rend, perro.modelo, perro.pos, perro.yaw, perro.pose);
        if (pastor.modelo >= 0) personajes.dibujar(rend, pastor.modelo, pastor.pos, pastor.yaw, pastor.pose);
        if (jug.visible() && sesionActiva()) jug.dibujar(rend, agentes.personajes);
        rend.terminarSombra(anchoFb, altoFb);
        glEnable(GL_CULL_FACE);
    }

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(fase == F_MENU || fase == F_RESULTADOS ? 50.0 : 72.0, (double)anchoFb / std::max(1, altoFb), 0.05, 250.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(ojoW.x, ojoW.y, ojoW.z, objW.x, objW.y, objW.z, 0, 1, 0);
    glTranslatef(dVis.x, dVis.y, dVis.z);
    float mv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);

    rend.usarShader(true);
    rend.fijarVista(mv);
    Vec3 ambiente = esc.corteEnergia ? Vec3(0.20f, 0.20f, 0.24f) : Vec3(0.34f, 0.34f, 0.36f);
    rend.fijarLuces(esc.luces(ojo, tReloj), dirSol, Vec3(0.70f, 0.65f, 0.55f), ambiente);
    rend.aplicarSombra(true);
    rend.interior(esc.edificio, esc.corteEnergia ? 0.10f : 0.22f);
    rend.polvo(polvo, Vec3(0.62f, 0.58f, 0.52f));
    esc.dibujarOpacos(rend, fisica, conTecho);
    agentes.dibujar(rend);
    if (perro.modelo >= 0) personajes.dibujar(rend, perro.modelo, perro.pos, perro.yaw, perro.pose);
    if (pastor.modelo >= 0) personajes.dibujar(rend, pastor.modelo, pastor.pos, pastor.yaw, pastor.pose);
    if (jug.visible() && sesionActiva()) jug.dibujar(rend, agentes.personajes);
    esc.dibujarTransparentes(rend, tReloj);
    rend.usarShader(false);

    glDisable(GL_CULL_FACE);
    esc.dibujarTextos();
    esc.dibujarPeligros(tReloj);
    esc.dibujarParticulas();
    if (mostrarRuta && ruta.size() > 1 && sesionActiva()) {     // ruta sugerida en el piso
        glLineWidth(4);
        glColor3f(1.0f, 0.85f, 0.1f);
        glBegin(GL_LINE_STRIP);
        for (const auto& p : ruta) glVertex3f(p.x, 0.05f, p.z);
        glEnd();
        glLineWidth(1);
    }
    dibujarHUD();
}

// ---------------------------------------------------------------------
//  Interfaz 2D
// ---------------------------------------------------------------------
void Simulador::dibujarHUD() {
    float W, H;
    medidasHud(W, H);
    HUD::inicio2D((int)std::lround(W), (int)std::lround(H));

    if (fase == F_MENU) { dibujarMenu(); if (instrucciones) dibujarInstrucciones(); HUD::fin2D(); return; }
    if (fase == F_RESULTADOS) { dibujarResultados(); HUD::fin2D(); return; }

    float intens = tSismo >= 0 ? sismo.intensidad(tSismo) : 0;
    // destello rojo al ser golpeado y viñeta de polvo
    if (destello > 0) HUD::panel(0, 0, W, H, Vec3(0.8f, 0, 0), destello * 0.45f);
    if (intens > 0.05f) HUD::panel(0, 0, W, H, Vec3(0.35f, 0.3f, 0.25f), intens * 0.12f);

    // mira
    if (jug.vista == 0) {
        glColor4f(1, 1, 1, 0.7f);
        glBegin(GL_LINES);
        glVertex2f(W / 2 - 8, H / 2); glVertex2f(W / 2 + 8, H / 2);
        glVertex2f(W / 2, H / 2 - 8); glVertex2f(W / 2, H / 2 + 8);
        glEnd();
    }

    // panel de fase (arriba a la izquierda): fondo degradado, franja del color de la fase
    // y título que entra deslizándose al cambiar de fase
    const float entra = 1.0f - std::pow(1.0f - limitar(tFase / 0.45f, 0, 1), 3.0f);
    HUD::degradado(12, H - 132, 470, 120, Vec3(0.02f, 0.04f, 0.07f), 0.45f, 0.82f);
    auto titulo = [&](const std::string& t, const Vec3& c) {
        HUD::degradado(12, H - 132, 5, 120, c, 0.95f, 0.95f);
        const float w = HUD::anchoVector(t, 17);
        HUD::textoVector(28 + w / 2 - 40 * (1 - entra), H - 45, t, 17, c, 2.0f, entra);
    };
    const Sala* sala = esc.salaEn(jug.pos);
    std::string ubic = sala ? sala->nombre : (esc.enPuntoReunion(jug.pos) ? "Punto de reunión" : "Exterior");
    int zona = esc.zonaSeguraEn(jug.pos);
    if (fase == F_EXPLORACION) {
        titulo("FASE 1 · RECONOCIMIENTO", CELESTE);
        HUD::texto(24, H - 64, "Recorre el edificio y ubica zonas seguras y salidas.", FUENTE_PEQUENA, BLANCO);
        HUD::texto(24, H - 84, "Zonas seguras reconocidas: " + std::to_string(eval.zonasVistas.size()) + "/" + std::to_string(eval.totalZonas) +
                   "    Salidas: " + std::to_string(eval.salidasVistas.size()) + "/" + std::to_string(eval.totalSalidas), FUENTE_PEQUENA, VERDE);
        HUD::texto(24, H - 104, tactil ? "El sismo puede ocurrir en cualquier momento." : "El sismo puede ocurrir en cualquier momento.  [G] iniciar ahora", FUENTE_PEQUENA, GRIS);
    } else if (fase == F_ALERTA || fase == F_SISMO) {
        bool parpadeo = std::fmod(tReloj, 0.6f) < 0.35f;
        titulo(fase == F_ALERTA ? "¡ALERTA SÍSMICA!" : "FASE 2 · PROTECCIÓN DURANTE EL SISMO", fase == F_ALERTA && parpadeo ? ROJO : NARANJA);
        HUD::texto(24, H - 64, "Ubícate en una ZONA SEGURA, agáchate [C], cúbrete y sujétate.", FUENTE_PEQUENA, BLANCO);
        Vec3 a = tSismo >= 0 ? sismo.aceleracion(tSismo) : Vec3();
        HUD::texto(24, H - 88, fmt("Aceleración del suelo: %.2f g", longitudXZ(a) / GRAV), FUENTE_PEQUENA, AMARILLO);
        HUD::barra(220, H - 94, 240, 14, longitudXZ(a) / (GRAV * std::max(0.05f, sismo.pga())), Vec3(1.0f, 0.4f, 0.15f));
        std::string est = zona >= 0 ? (jug.agachado ? "PROTEGIDO en zona segura" : "En zona segura: ¡agáchate! [C]")
                                    : "Fuera de zona segura";
        HUD::texto(24, H - 112, est, FUENTE_PEQUENA, zona >= 0 ? (jug.agachado ? VERDE : AMARILLO) : ROJO);
        if (fase == F_ALERTA) {                           // late y aparece con un golpe de escala
            float p = (1.0f + 0.07f * std::sin(tReloj * 9.0f)) * (0.6f + 0.4f * entra);
            HUD::textoVector(W / 2, H * 0.50f, "¡ALERTA SÍSMICA!", 46 * p, ROJO, 4.0f, entra);
        }
    } else if (fase == F_EVACUACION) {
        titulo("FASE 3 · EVACUACIÓN", VERDE);
        HUD::texto(24, H - 64, "Camina (sin correr) hacia el PUNTO DE REUNIÓN exterior.", FUENTE_PEQUENA, BLANCO);
        float d = nav.distancia(jug.pos);
        float resta = dif.limiteEvacuacion - tFase;
        HUD::texto(24, H - 88, fmt2("Tiempo restante: %.0f s     Distancia a la meta: %.0f m", std::max(0.0f, resta), std::isfinite(d) ? d : -1),
                   FUENTE_PEQUENA, resta < 30 && std::fmod(tReloj, 0.8f) < 0.4f ? ROJO : AMARILLO);
        if (tReplica >= 0 && !replica.terminado(tReplica) && replica.intensidad(tReplica) > 0.15f)
            HUD::textoVector(W / 2 + 4 * std::sin(tReloj * 31.0f), H * 0.50f, "¡RÉPLICA!", 50 * (1.0f + 0.06f * std::sin(tReloj * 10.0f)),
                             std::fmod(tReloj, 0.5f) < 0.3f ? ROJO : NARANJA, 4.0f);
        HUD::texto(24, H - 112, "Ocupantes a salvo: " + std::to_string(agentes.aSalvo()) + "/" + std::to_string(agentes.agentes.size()) +
                   (tactil ? "" : "     [R] ruta sugerida"), FUENTE_PEQUENA, GRIS);
    }
    HUD::degradado(W - 272, H - 122, 260, 112, Vec3(0.02f, 0.04f, 0.07f), 0.45f, 0.8f);
    HUD::texto(W - 260, H - 30, "Ubicación: " + ubic, FUENTE_PEQUENA, BLANCO);
    if (jug.intentoAgachado && !piloto)
        HUD::textoCentrado(W / 2, H * 0.30f, tactil ? "Agachado no puedes moverte: toca «Pararse»" : "Agachado no puedes moverte: [C] para levantarte", FUENTE_NORMAL, AMARILLO);
    HUD::texto(W - 260, H - 48, jug.agachado ? "Postura: agachado" : (jug.corriendo ? "Postura: corriendo" : "Postura: de pie"),
               FUENTE_PEQUENA, jug.corriendo ? NARANJA : BLANCO);
    if (piloto) HUD::texto(W - 260, H - 66, "MODO DEMOSTRACIÓN [F5]", FUENTE_PEQUENA, AMARILLO);
    // salud y dificultad
    {
        float s = jug.salud / 100.0f;
        Vec3 c = s > 0.6f ? Vec3(0.3f, 0.9f, 0.4f) : s > 0.3f ? AMARILLO : ROJO;
        HUD::texto(W - 260, H - 88, fmt("Salud %.0f", jug.salud), FUENTE_PEQUENA, c);
        HUD::barra(W - 180, H - 93, 160, 12, s, c);
        HUD::texto(W - 260, H - 108, std::string("Dificultad: ") + dif.nombre, FUENTE_PEQUENA, GRIS);
        if (jug.aturdido())
            HUD::textoVector(W / 2 + 6 * std::sin(tReloj * 25.0f), H * 0.36f, "¡Perdiste el equilibrio!", 32, NARANJA, 3.0f);
    }

    // mensajes emergentes: bajan deslizándose con un pequeño rebote, con una barra del
    // color del mensaje; al terminar se desvanecen hacia arriba
    float y = H * (tactil ? 0.60f : 0.80f);          // en el celular, debajo de la fila de botones
    for (const auto& m : mensajes) {
        const float edad = 5.0f - m.t;
        const float e = limitar(edad / 0.35f, 0, 1);
        const float entrada = 1.0f - std::pow(1.0f - e, 3.0f) + 0.06f * std::sin(e * PI_F);
        const float sale = limitar(m.t / 0.5f, 0, 1);
        const float a = limitar(e * 1.5f, 0, 1) * sale;
        const float yy = y + (1.0f - entrada) * 30.0f + (1.0f - sale) * 16.0f;
        const float w = (float)HUD::anchoTexto(m.texto, FUENTE_NORMAL) + 60, h = 38;
        const float x0 = W / 2 - w / 2;
        HUD::degradado(x0, yy - 12, w, h, Vec3(0.02f, 0.04f, 0.07f), 0.88f * a, 0.70f * a);
        HUD::degradado(x0, yy - 12, 6, h, m.color, 0.95f * a, 0.95f * a);
        HUD::degradado(x0, yy - 12 + h - 2, w * entrada, 2, m.color, 0.5f * a, 0.5f * a);
        HUD::textoCentrado(W / 2 + 4, yy, m.texto, FUENTE_NORMAL, m.color, a);
        y -= 46 * std::min(1.0f, entrada);
    }

    if (minimapa && tactil) HUD::minimapa(W - 150, H - 292, 160, 156, esc, fisica, agentes, jug, ruta, mostrarRuta);   // abajo van los botones
    else if (minimapa) HUD::minimapa(W - 300, 16, 280, 224, esc, fisica, agentes, jug, ruta, mostrarRuta);

    if (depuracion) {
        HUD::panel(12, 16, 330, 178, Vec3(0, 0, 0), 0.6f);
        float yy = 176;
        auto linea = [&](const std::string& s) { HUD::texto(20, yy, s, FUENTE_PEQUENA, CELESTE); yy -= 16; };
        linea(fmt2("FPS: %.0f   Fotograma: %.2f ms", fpsSuave, msFrame));
        linea(fmt("Física: %.3f ms/fotograma (paso fijo 120 Hz)", msFisica));
        linea("Triángulos: " + std::to_string(rend.triangulos) + "   Draw calls: " + std::to_string(rend.llamadas));
        linea("Cuerpos: " + std::to_string(fisica.cuerpos.size()) + "   despiertos: " + std::to_string(fisica.cuerposDespiertos()));
        linea("Pares amplios/estrechos: " + std::to_string(fisica.paresAmplios) + "/" + std::to_string(fisica.paresEstrechos) +
              "  subpasos CCD: " + std::to_string(fisica.subpasos));
        linea(fmt2("A*: %.2f ms   replanificaciones: %.0f", nav.msUltimaBusqueda, nav.replanificaciones));
        linea(fmt2("PGA: %.2f g   t sismo: %.1f s", sismo.pga(), tSismo));
        linea(fmt2("Duración significativa D5-95: %.1f - %.1f s", sismo.inicioFuerte(), sismo.finFuerte()));
        linea("Partículas: " + std::to_string(esc.particulas.size()) + "   semilla: " + std::to_string(semillaActual));
        linea(sismo.esRegistroReal() ? "Acelerograma: registro real (CSV)" : "Acelerograma: sintético");
    } else if (!tactil) {
        HUD::texto(16, 16, "[H] controles   [P] pausa   [F3] rendimiento", FUENTE_PEQUENA, GRIS, 0.8f);
    }

    if (pausa) {
        HUD::panel(0, 0, W, H, Vec3(0, 0, 0), 0.55f);
        HUD::textoCentrado(W / 2, H / 2 + 60, "PAUSA", FUENTE_GRANDE, BLANCO);
    }
    if (pausa && !tactil) {
        HUD::textoCentrado(W / 2, H / 2 + 20, "[P] o [ESC] Continuar", FUENTE_NORMAL, VERDE);
        HUD::textoCentrado(W / 2, H / 2 - 10, "[Q] Abandonar el ejercicio (se registra como interrumpido)", FUENTE_NORMAL, NARANJA);
        HUD::textoCentrado(W / 2, H / 2 - 40, "[H] Ver controles", FUENTE_NORMAL, GRIS);
    }
    if (instrucciones) dibujarInstrucciones();
    HUD::fin2D();
}

// Pantalla de inicio: título sobre una franja, opciones a la izquierda y
// resumen del escenario a la derecha; de fondo, la cámara orbita el salón y el parque.
void Simulador::dibujarMenu() {
    float W, H;
    medidasHud(W, H);
    const float t = tReloj;
    // degradado oscuro arriba y abajo para que el título y los botones resalten
    const Vec3 noche(0.01f, 0.02f, 0.04f);
    HUD::degradado(0, H - 340, W, 340, noche, 0.0f, 0.78f);
    HUD::degradado(0, 0, W, H * 0.48f, noche, 0.85f, 0.0f);
    // título
    const float tam = std::min(130.0f, H * 0.12f);
    HUD::textoVector(W / 2, H - 60 - tam, "SISMO", tam, Vec3(1.0f, 0.97f, 0.92f), tam * 0.075f);
    HUD::panel(W / 2 - 230, H - 82 - tam, 460, 4, Vec3(0.95f, 0.45f, 0.10f), 0.95f);
    HUD::textoVector(W / 2, H - 130 - tam, "SIMULADOR DE EVACUACIÓN", tam * 0.26f, Vec3(1.0f, 0.62f, 0.22f), 3.0f);
    HUD::textoCentrado(W / 2, H - 168 - tam, "Protégete durante el sismo y llega a salvo al punto de reunión del parque",
                       FUENTE_NORMAL, CELESTE);

    // selector de dificultad: tres botones
    const char* nombres[] = {"BÁSICO", "INTERMEDIO", "AVANZADO"};
    const Vec3 colores[] = {Vec3(0.2f, 0.75f, 0.4f), Vec3(0.95f, 0.6f, 0.15f), Vec3(0.9f, 0.25f, 0.2f)};
    const AABB b0 = botonDificultad(0, W, H);
    const float bw = b0.max.x - b0.min.x, bh = b0.max.y - b0.min.y, yb = b0.min.y;
    HUD::textoCentrado(W / 2, yb + bh + 24, tactil ? "ELIGE LA DIFICULTAD" : "ELIGE LA DIFICULTAD   ( D  o  flechas )", FUENTE_NORMAL, Vec3(0.75f, 0.8f, 0.85f));
    for (int k = 0; k < 3; ++k) {
        const float x = botonDificultad(k, W, H).min.x;
        const bool sel = cfg.dificultad == k;
        const float pulso = sel ? 0.85f + 0.1f * std::sin(t * 4.0f) : 0.55f;
        HUD::panel(x, yb, bw, bh, sel ? colores[k] : Vec3(0.03f, 0.05f, 0.08f), sel ? pulso : 0.75f);
        HUD::marco(x, yb, bw, bh, sel ? Vec3(1, 1, 1) : colores[k], sel ? 0.95f : 0.6f, sel ? 3.0f : 2.0f);
        HUD::textoVector(x + bw / 2, yb + 18, nombres[k], 22, sel ? Vec3(1, 1, 1) : colores[k] * 0.9f + Vec3(0.1f, 0.1f, 0.1f), 2.5f);
    }
    // qué trae el nivel, en una línea
    Dificultad d = Dificultad::crear(cfg.dificultad);
    std::vector<std::string> rasgos;
    if (d.replica > 0) rasgos.push_back("réplica");
    if (d.vigaSalidaB) rasgos.push_back("viga caída en la salida libre");
    if (d.montones > 0) rasgos.push_back(std::to_string(d.montones) + " montones de escombros");
    if (d.cadenciaDirigidos > 0) rasgos.push_back("escombros que caen cerca de ti");
    if (d.probTropiezo > 0) rasgos.push_back("pérdida de equilibrio");
    std::string linea;
    for (size_t k = 0; k < rasgos.size() && k < 3; ++k) linea += (k ? "  ·  " : "") + rasgos[k];
    linea += fmt("  ·  %.0f s para evacuar", d.limiteEvacuacion);
    linea[0] = (char)std::toupper((unsigned char)linea[0]);
    HUD::textoCentrado(W / 2, yb - 32, linea, FUENTE_NORMAL, BLANCO);

    // llamado a jugar
    const float a = 0.55f + 0.45f * (0.5f + 0.5f * std::sin(t * 3.2f));
    if (!tactil) HUD::textoVector(W / 2, H * 0.155f, "PULSA ENTER PARA JUGAR", 34, Vec3(0.35f, 1.0f, 0.55f), 3.5f, a);

    // teclas y aviso, en la franja inferior
    if (!tactil) HUD::textoCentrado(W / 2, 40, fmt("[H] Controles      [+ / -] Intensidad del sismo: %.2f g      [F5] Demostración: ", cfg.pga) +
                       (piloto ? "SÍ" : "NO") + "      [ESC] Salir", FUENTE_PEQUENA, BLANCO);
    HUD::textoCentrado(W / 2, 18, "Complementa (no reemplaza) los simulacros de INDECI", FUENTE_PEQUENA, GRIS);
}

void Simulador::dibujarInstrucciones() {
    float W, H;
    medidasHud(W, H);
    HUD::panel(W / 2 - 300, H / 2 - 220, 600, 440, Vec3(0.02f, 0.04f, 0.06f), 0.92f);
    HUD::textoCentrado(W / 2, H / 2 + 185, "CONTROLES", FUENTE_GRANDE, BLANCO);
    const char* lineas[] = {
        "W A S D / flechas   Caminar",
        "Ratón               Mirar (orientar la cámara)",
        "Shift               Correr (se registra como conducta de riesgo)",
        "C                   Agacharse / levantarse",
        "Espacio             Saltar (escombros bajos)",
        "V                   Cámara: primera / segunda / tercera persona",
        "M                   Mostrar u ocultar el minimapa",
        "R                   Ruta sugerida al punto de reunión (ayuda)",
        "G                   Iniciar el sismo (durante el reconocimiento)",
        "P / ESC             Pausa (Q para abandonar)",
        "F3                  Panel de rendimiento (FPS, triángulos, física)",
        "F5                  Modo demostración (piloto automático)",
        "F12                 Guardar captura de pantalla (PNG)",
        "",
        "Protocolo: 1) reconoce zonas seguras y salidas; 2) al oír la alerta",
        "ve a la zona segura y agáchate; 3) cuando pare el movimiento,",
        "evacúa caminando al punto de reunión, evitando escombros.",
    };
    float y = H / 2 + 150;
    for (const char* l : lineas) { HUD::texto(W / 2 - 270, y, l, FUENTE_PEQUENA, l[0] == 'P' && l[1] == 'r' ? AMARILLO : BLANCO); y -= 21; }
    HUD::textoCentrado(W / 2, H / 2 - 205, "[H] cerrar", FUENTE_PEQUENA, GRIS);
}

// Pantalla final: lo esencial (titular, estrellas, puntaje, 4 datos y 2 consejos).
// Las estadísticas completas y el rendimiento quedan en dibujarDetalles() ([TAB]).
void Simulador::dibujarResultados() {
    if (verDetalles) { dibujarDetalles(); return; }
    float W, H;
    medidasHud(W, H);
    const float t = tResultados;
    HUD::panel(0, 0, W, H, Vec3(0.0f, 0.01f, 0.03f), 0.55f);
    const float cw = std::min(900.0f, W - 80), ch = std::min(640.0f, H - 60);
    const float cx = W / 2, x0 = cx - cw / 2, y0 = H / 2 - ch / 2;
    const Vec3 cn = eval.completado ? (eval.puntaje >= 65 ? VERDE : AMARILLO) : (eval.herido ? ROJO : NARANJA);
    HUD::panel(x0, y0, cw, ch, Vec3(0.02f, 0.04f, 0.07f), 0.92f);
    HUD::marco(x0, y0, cw, ch, cn, 0.9f, 3.0f);
    HUD::panel(x0, y0 + ch - 6, cw, 6, cn, 0.9f);

    // titular
    std::string titulo = eval.abandonado ? "EJERCICIO INTERRUMPIDO"
                       : eval.completado ? (eval.herido ? "A SALVO, PERO HERIDO" : "¡A SALVO!")
                       : eval.herido ? "TE LESIONASTE" : "NO LLEGASTE A TIEMPO";
    float yt = y0 + ch - 90;
    HUD::textoVector(cx, yt, titulo, 52, cn, 5.0f);
    if (eval.modoDemo) HUD::textoCentrado(cx, yt - 26, "(modo demostración)", FUENTE_PEQUENA, GRIS);

    // estrellas (aparecen una a una)
    int estrellas = eval.puntaje >= 85 ? 3 : eval.puntaje >= 65 ? 2 : eval.puntaje >= 40 ? 1 : 0;
    if (!eval.completado) estrellas = std::min(estrellas, 1);
    const float ye = yt - 85;
    for (int k = 0; k < 3; ++k) {
        float aparece = limitar((t - 0.3f - 0.35f * k) / 0.25f, 0, 1);
        bool llena = k < estrellas;
        float r = 34 * (llena ? (0.6f + 0.4f * aparece + 0.15f * std::sin(aparece * 3.1416f)) : 1.0f);
        HUD::estrella(cx + (k - 1) * 95, ye + (k == 1 ? 10 : 0), r, llena ? Vec3(1.0f, 0.82f, 0.2f) : Vec3(0.35f, 0.38f, 0.42f),
                      llena ? aparece : 0.8f, llena);
    }

    // puntaje
    const float yp = ye - 115;
    float cuenta = eval.puntaje * limitar(t / 1.2f, 0, 1);       // el número sube al abrir la pantalla
    HUD::textoVector(cx, yp, fmt("%.0f", cuenta), 64, BLANCO, 5.0f);
    HUD::textoCentrado(cx, yp - 26, "PUNTOS  ·  " + eval.nivel, FUENTE_NORMAL, cn);

    // cuatro datos clave
    auto seg = [](float v) { return v >= 0 ? fmt("%.1f s", v) : std::string("—"); };
    float mov = (eval.completado && eval.tInicioEvac >= 0) ? eval.tLlegada - eval.tInicioEvac : -1;
    struct Dato { const char* nombre; std::string valor; bool bien; } datos[] = {
        {"REACCIÓN", seg(eval.tiempoReaccion()), eval.tiempoReaccion() >= 0 && eval.tiempoReaccion() < 3},
        {"PROTEGIDO", eval.tFuerte > 0 ? fmt("%.0f %%", 100 * eval.tProtegido / eval.tFuerte) : "—",
         eval.tFuerte > 0 && eval.tProtegido / eval.tFuerte > 0.8f},
        {"EVACUACIÓN", seg(mov), mov >= 0},
        {"SALUD", fmt("%.0f %%", eval.salud), eval.salud >= 70},
    };
    const float tw = (cw - 100) / 4, th = 92, yd = yp - 150;
    for (int k = 0; k < 4; ++k) {
        float x = x0 + 50 + k * tw;
        HUD::panel(x + 6, yd, tw - 12, th, Vec3(0.05f, 0.08f, 0.12f), 0.95f);
        HUD::marco(x + 6, yd, tw - 12, th, datos[k].bien ? VERDE : NARANJA, 0.55f, 2.0f);
        HUD::textoCentrado(x + tw / 2, yd + th - 24, datos[k].nombre, FUENTE_PEQUENA, GRIS);
        HUD::textoVector(x + tw / 2, yd + 20, datos[k].valor, 30, datos[k].bien ? BLANCO : Vec3(1.0f, 0.75f, 0.45f), 2.5f);
    }

    // hasta dos consejos (lo que más conviene mejorar)
    std::vector<std::string> consejos;
    for (const auto& r : eval.retro) {
        bool positivo = r.find("Bien") == 0 || r.find("rápido") != std::string::npos || r.find("Evacuaste") == 0 ||
                        r.find("Punto de reunión") == 0 || r.find("Ocupantes") == 0 || r.find("correcto") != std::string::npos ||
                        r.find("Excelente") != std::string::npos;
        if (!positivo && consejos.size() < 2) consejos.push_back(r);
    }
    float yc = yd - 40;
    if (consejos.empty()) HUD::textoCentrado(cx, yc, "¡Excelente! Seguiste el protocolo: agáchate, cúbrete, sujétate y evacúa caminando.", FUENTE_NORMAL, VERDE);
    for (const auto& c : consejos) {                    // se parte en líneas que quepan en la tarjeta
        std::string resto = "Consejo: " + c, linea;
        std::istringstream palabras(resto);
        for (std::string p; palabras >> p;) {
            std::string prueba = linea.empty() ? p : linea + " " + p;
            if (HUD::anchoTexto(prueba, FUENTE_NORMAL) > cw - 80) { HUD::textoCentrado(cx, yc, linea, FUENTE_NORMAL, AMARILLO); yc -= 22; linea = p; }
            else linea = prueba;
        }
        if (!linea.empty()) { HUD::textoCentrado(cx, yc, linea, FUENTE_NORMAL, AMARILLO); yc -= 30; }
    }

    // acciones
    if (!tactil) HUD::textoCentrado(cx, y0 + 26, "[ENTER] Menú      [R] Repetir      [TAB] Ver detalles      [ESC] Salir", FUENTE_NORMAL, BLANCO);
}

void Simulador::dibujarDetalles() {
    float W, H;
    medidasHud(W, H);
    HUD::panel(40, 30, W - 80, H - 60, Vec3(0.02f, 0.04f, 0.06f), 0.85f);
    HUD::textoCentrado(W / 2, H - 70, std::string(eval.completado ? "EJERCICIO COMPLETADO" : "EJERCICIO NO COMPLETADO") +
                       (eval.modoDemo ? "  (modo demostración)" : ""), FUENTE_GRANDE, eval.completado ? VERDE : NARANJA);
    Vec3 cn = eval.puntaje >= 80 ? VERDE : eval.puntaje >= 60 ? AMARILLO : ROJO;
    // columna izquierda: puntaje
    float x = 80, y = H - 120;
    HUD::texto(x, y, fmt("Puntaje: %.0f / 100", eval.puntaje), FUENTE_GRANDE, cn); y -= 28;
    HUD::texto(x, y, "Nivel de preparación: " + eval.nivel, FUENTE_NORMAL, cn); y -= 34;
    HUD::texto(x, y, fmt("Protección  %.1f / 35", eval.pProteccion), FUENTE_PEQUENA, BLANCO); HUD::barra(x + 150, y - 3, 180, 12, eval.pProteccion / 35, VERDE); y -= 20;
    HUD::texto(x, y, fmt("Reacción    %.1f / 15", eval.pReaccion), FUENTE_PEQUENA, BLANCO); HUD::barra(x + 150, y - 3, 180, 12, eval.pReaccion / 15, VERDE); y -= 20;
    HUD::texto(x, y, fmt("Evacuación  %.1f / 25", eval.pEvacuacion), FUENTE_PEQUENA, BLANCO); HUD::barra(x + 150, y - 3, 180, 12, eval.pEvacuacion / 25, VERDE); y -= 20;
    HUD::texto(x, y, fmt("Conducta    %.1f / 25", eval.pConducta), FUENTE_PEQUENA, BLANCO); HUD::barra(x + 150, y - 3, 180, 12, eval.pConducta / 25, VERDE); y -= 34;

    HUD::texto(x, y, "Retroalimentación", FUENTE_NORMAL, CELESTE); y -= 22;
    for (const auto& r : eval.retro) { HUD::texto(x, y, "• " + r, FUENTE_PEQUENA, BLANCO); y -= 18; }

    // columna derecha: métricas
    float x2 = W / 2 + 60;
    y = H - 120;
    auto m = [&](const std::string& n, const std::string& v) { HUD::texto(x2, y, n, FUENTE_PEQUENA, GRIS); HUD::texto(x2 + 230, y, v, FUENTE_PEQUENA, BLANCO); y -= 18; };
    auto seg = [](float v) { return v >= 0 ? fmt("%.1f s", v) : std::string("—"); };
    HUD::texto(x2, y, "Desempeño (VD1)", FUENTE_NORMAL, CELESTE); y -= 22;
    m("Tiempo de reacción a la alerta", seg(eval.tiempoReaccion()));
    m("Tiempo hasta zona segura", seg(eval.tZona >= 0 && eval.tAlerta >= 0 ? eval.tZona - eval.tAlerta : -1));
    m("Tiempo protegido (agachado)", eval.tFuerte > 0 ? fmt("%.0f %%", 100 * eval.tProtegido / eval.tFuerte) : "—");
    m("Tiempo en zonas de riesgo", seg(eval.tRiesgo));
    m("Salir durante el sismo / correr", std::to_string(eval.errSalirSismo) + " / " + std::to_string(eval.errCorrer));
    m("Golpes / contactos con obstáculos", std::to_string(eval.golpes) + " / " + std::to_string(eval.contactos));
    m("Retrocesos en la ruta", std::to_string(eval.retrocesos));
    m("Ruta bloqueada encontrada", eval.vioBloqueo ? "sí" : "no");
    m("Salida utilizada", eval.salidaUsada >= 0 ? esc.salidas[eval.salidaUsada].nombre : "—");
    float pre = (eval.tInicioEvac >= 0 && eval.tFinSismo >= 0) ? eval.tInicioEvac - eval.tFinSismo : -1;
    float mov = (eval.completado && eval.tInicioEvac >= 0) ? eval.tLlegada - eval.tInicioEvac : -1;
    m("Pre-movimiento / desplazamiento", seg(pre) + " / " + seg(mov));
    m("Distancia recorrida", fmt("%.0f m", eval.distancia));
    m("Zonas seguras reconocidas", std::to_string(eval.zonasVistas.size()) + " de " + std::to_string(eval.totalZonas));
    m("Salidas reconocidas", std::to_string(eval.salidasVistas.size()) + " de " + std::to_string(eval.totalSalidas));
    y -= 10;
    HUD::texto(x2, y, "Rendimiento técnico (HE5)", FUENTE_NORMAL, CELESTE); y -= 22;
    m("FPS (mediana)", fmt("%.0f", eval.fpsMediana));
    m("Tiempo por fotograma p95", fmt("%.2f ms", eval.p95ms));
    m("Fotogramas lentos (> 33,3 ms)", fmt("%.1f %%", eval.pctLentos));
    m("Física p95", fmt("%.3f ms", eval.p95fisica));
    m("Triángulos / draw calls (máx.)", std::to_string(eval.trisMax) + " / " + std::to_string(eval.llamadasMax));

    HUD::textoCentrado(W / 2, 64, "Resultados guardados en la carpeta resultados/ (sesiones.csv, eventos y rendimiento)", FUENTE_PEQUENA, GRIS);
    if (!tactil) HUD::textoCentrado(W / 2, 44, "[TAB] Volver al resumen     [ENTER] Menú     [R] Repetir     [ESC] Salir", FUENTE_NORMAL, VERDE);
}

// ---------------------------------------------------------------------
//  Entrada
// ---------------------------------------------------------------------
void Simulador::cbTeclado(GLFWwindow* w, int tecla, int, int accion, int) {
    static_cast<Simulador*>(glfwGetWindowUserPointer(w))->teclado(tecla, accion);
}

void Simulador::cbRaton(GLFWwindow* w, double x, double y) {
    Simulador* s = static_cast<Simulador*>(glfwGetWindowUserPointer(w));
    if (s->primerRaton) { s->ratonX = x; s->ratonY = y; s->primerRaton = false; return; }
    double dx = x - s->ratonX, dy = y - s->ratonY;
    s->ratonX = x; s->ratonY = y;
    if (s->ratonCapturado && !s->pausa && s->sesionActiva() && !s->piloto) s->jug.raton(dx, dy);
}

void Simulador::cbTamano(GLFWwindow* w, int ancho, int alto) {
    Simulador* s = static_cast<Simulador*>(glfwGetWindowUserPointer(w));
    s->anchoFb = ancho; s->altoFb = alto;
}

void Simulador::teclado(int tecla, int accion) {
    if (accion != GLFW_PRESS) return;
    if (tecla == GLFW_KEY_F12) {
        std::filesystem::create_directories("resultados");
        char n[64]; std::snprintf(n, sizeof(n), "resultados/captura_%ld.png", (long)std::time(nullptr));
        guardarCaptura(n);
        mensaje("Captura guardada", BLANCO);
        return;
    }
    if (tecla == GLFW_KEY_H || tecla == GLFW_KEY_F1 || (tecla == GLFW_KEY_I && fase == F_MENU)) { instrucciones = !instrucciones; return; }
    if (tecla == GLFW_KEY_F3) { depuracion = !depuracion; return; }
    if (tecla == GLFW_KEY_F5) { piloto = !piloto; if (!piloto) jug.entradaExterna = false; return; }

    switch (fase) {
    case F_MENU:
        if (tecla == GLFW_KEY_ENTER || tecla == GLFW_KEY_KP_ENTER) { audio.ui(Audio::UI_CONFIRMAR); instrucciones = false; nuevaSesion(); }
        else if (tecla == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(ventana, 1);
        else if (tecla == GLFW_KEY_EQUAL || tecla == GLFW_KEY_KP_ADD) { cfg.pga = std::min(0.80f, cfg.pga + 0.05f); audio.ui(Audio::UI_TIC); }
        else if (tecla == GLFW_KEY_MINUS || tecla == GLFW_KEY_KP_SUBTRACT) { cfg.pga = std::max(0.10f, cfg.pga - 0.05f); audio.ui(Audio::UI_TIC); }
        else if (tecla == GLFW_KEY_D || tecla == GLFW_KEY_RIGHT) { cfg.dificultad = (cfg.dificultad + 1) % 3; audio.ui(Audio::UI_CLIC); }
        else if (tecla == GLFW_KEY_LEFT) { cfg.dificultad = (cfg.dificultad + 2) % 3; audio.ui(Audio::UI_CLIC); }
        break;
    case F_RESULTADOS:
        if (tecla == GLFW_KEY_ENTER || tecla == GLFW_KEY_KP_ENTER) { audio.ui(Audio::UI_CONFIRMAR); fase = F_MENU; nuevaSesion(); fase = F_MENU; capturarRaton(false); }
        else if (tecla == GLFW_KEY_R) { audio.ui(Audio::UI_CONFIRMAR); nuevaSesion(); }
        else if (tecla == GLFW_KEY_TAB) { verDetalles = !verDetalles; audio.ui(Audio::UI_CLIC); }
        else if (tecla == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(ventana, 1);
        break;
    default:   // sesión activa
        if (tecla == GLFW_KEY_ESCAPE || tecla == GLFW_KEY_P) {
            pausa = !pausa;
            capturarRaton(!pausa);
            audio.retumbo(0);
            if (pausa) eval.registrar(tSesion, "PAUSA");
        } else if (pausa && tecla == GLFW_KEY_Q) {             // CU-08: interrumpir sesión
            pausa = false;
            eval.abandonado = true;
            eval.finalizar(tSesion, false, semillaActual, sismo.pga(), esc.bloqueo, nav.replanificaciones,
                           agentes.aSalvo(), (int)agentes.agentes.size());
            cambiarFase(F_RESULTADOS);
        } else if (!pausa) {
            if (tecla == GLFW_KEY_C) { if (jug.enSuelo) jug.agachado = !jug.agachado; }
            else if (tecla == GLFW_KEY_SPACE) jug.saltar();
            else if (tecla == GLFW_KEY_V) {
                jug.vista = (jug.vista + 1) % 3;
                const char* n[] = {"Cámara: primera persona", "Cámara: segunda persona (de frente)", "Cámara: tercera persona"};
                mensaje(n[jug.vista], BLANCO);
            }
            else if (tecla == GLFW_KEY_M) minimapa = !minimapa;
            else if (tecla == GLFW_KEY_R) {
                mostrarRuta = !mostrarRuta; tRuta = 0;
                if (mostrarRuta) eval.registrar(tSesion, "AYUDA_RUTA", "mostró la ruta sugerida");
            }
            else if (tecla == GLFW_KEY_G && fase == F_EXPLORACION) cambiarFase(F_ALERTA);
        }
        break;
    }
}

// Captura de pantalla en PNG (stb_image_write)
void Simulador::guardarCaptura(const std::string& ruta) {
    guardarPNG(ruta, anchoFb, altoFb);
}
