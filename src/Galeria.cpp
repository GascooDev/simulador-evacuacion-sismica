// =====================================================================
//  Galeria.cpp — Vista previa de los personajes (SimuladorSismo --galeria)
//  Genera capturas PNG en resultados/galeria/: estudiantes y docentes de
//  frente y de espalda, primeros planos de los rostros y poses animadas.
// =====================================================================
#include "Personajes.h"
#include "HUD.h"
#include "GL.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <filesystem>

namespace {

const int ANCHO = 1600, ALTO = 860;

struct Figura { int id; Vec3 pos; float yaw; PosePersona pose; };

void escena(Renderizador& r, const Personajes& per, const std::vector<Figura>& figs,
            const Vec3& ojo, const Vec3& obj, float fov, int vx, int vy, int vw, int vh) {
    glViewport(vx, vy, vw, vh);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, vy, vw, vh);
    glClearColor(0.80f, 0.85f, 0.90f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_MULTISAMPLE);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(fov, (double)vw / vh, 0.05, 100.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(ojo.x, ojo.y, ojo.z, obj.x, obj.y, obj.z, 0, 1, 0);
    float mv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    r.usarShader(true);
    r.fijarVista(mv);
    std::vector<Luz> luces = {{ojo + Vec3(-2.5f, 1.5f, 0.5f), Vec3(0.35f, 0.33f, 0.30f)}};
    r.fijarLuces(luces, normalizar(Vec3(0.35f, -0.8f, -0.55f)), Vec3(0.78f, 0.74f, 0.68f), Vec3(0.42f, 0.43f, 0.46f));
    r.interior(AABB(Vec3(1000, 0, 1000), Vec3(1001, 1, 1001)), 1.0f);
    r.polvo(0, Vec3());
    r.emisivo(0); r.alfa(1); r.brillo(0.08f);
    r.patron(P_BALDOSA);
    r.dibujarCaja(AABB(Vec3(-30, -0.2f, -30), Vec3(30, 0, 30)), Vec3(0.80f, 0.78f, 0.74f));
    r.patron(P_NINGUNO);
    r.brillo(0.18f);
    for (const auto& f : figs) per.dibujar(r, f.id, f.pos, f.yaw, f.pose);
    r.usarShader(false);
}

void etiquetas(const Personajes& per, const std::vector<Figura>& figs, float dy) {
    double mv[16], pr[16];
    float mvf[16], prf[16];
    int vp[4];
    glGetFloatv(GL_MODELVIEW_MATRIX, mvf);
    glGetFloatv(GL_PROJECTION_MATRIX, prf);
    for (int k = 0; k < 16; ++k) { mv[k] = mvf[k]; pr[k] = prf[k]; }
    glGetIntegerv(GL_VIEWPORT, vp);
    std::vector<std::pair<Vec3, std::string>> textos;
    for (const auto& f : figs) {
        double x, y, z;
        gluProject(f.pos.x, f.pos.y + dy, f.pos.z, mv, pr, vp, &x, &y, &z);
        textos.push_back({Vec3((float)x, (float)y, 0), per.modelo(f.id).descripcion});
    }
    glViewport(0, 0, ANCHO, ALTO);
    HUD::inicio2D(ANCHO, ALTO);
    for (const auto& t : textos) {
        std::string nombre = t.second.substr(0, t.second.find(','));
        std::string rol = t.second.find(',') != std::string::npos ? t.second.substr(t.second.find(',') + 2) : "";
        float w = (float)std::max(HUD::anchoTexto(nombre, HUD::FUENTE_NORMAL), HUD::anchoTexto(rol, HUD::FUENTE_PEQUENA)) + 14;
        HUD::panel(t.first.x - w / 2, t.first.y - 22, w, 42, Vec3(1, 1, 1), 0.75f);
        HUD::textoCentrado(t.first.x, t.first.y + 2, nombre, HUD::FUENTE_NORMAL, Vec3(0.08f, 0.1f, 0.14f));
        HUD::textoCentrado(t.first.x, t.first.y - 15, rol, HUD::FUENTE_PEQUENA, Vec3(0.25f, 0.28f, 0.34f));
    }
    HUD::fin2D();
}

void titulo(const std::string& t) {
    glViewport(0, 0, ANCHO, ALTO);
    HUD::inicio2D(ANCHO, ALTO);
    HUD::panel(0, ALTO - 44, ANCHO, 44, Vec3(0.05f, 0.08f, 0.12f), 0.85f);
    HUD::textoCentrado(ANCHO / 2.0f, ALTO - 30, t, HUD::FUENTE_GRANDE, Vec3(1, 1, 1));
    HUD::fin2D();
}

}  // namespace

int ejecutarGaleria(const std::string& recursos) {
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_SAMPLES, 8);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    GLFWwindow* v = glfwCreateWindow(ANCHO, ALTO, "Galería de personajes", nullptr, nullptr);
    if (!v) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(v);
#ifndef __EMSCRIPTEN__
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) return 1;
#endif
    int fbw, fbh;
    glfwGetFramebufferSize(v, &fbw, &fbh);
    Renderizador r;
    if (!r.inicializar()) return 1;
    HUD::cargarFuente("assets/fuentes/aileron_64");
    Personajes per;
    if (!per.cargar(r, recursos + "/personajes3d")) return 1;
    std::filesystem::create_directories("resultados/galeria");

    // estudiantes (incluye al jugador) y docentes: los adultos miden más de 1,7 m o son mujeres
    std::vector<int> estudiantes, docentes;
    for (int i = 0; i < per.cantidad(); ++i)
        (per.modelo(i).descripcion.find("docente") != std::string::npos ? docentes : estudiantes).push_back(i);

    auto fila = [&](const std::vector<int>& ids, float yaw) {
        std::vector<Figura> f;
        float sep = 0.86f, x0 = -sep * (ids.size() - 1) / 2.0f;
        for (size_t i = 0; i < ids.size(); ++i) f.push_back({ids[i], Vec3(x0 + sep * i, 0, 0), yaw, PosePersona()});
        return f;
    };
    auto guardar = [&](const char* nombre) {
        std::string ruta = std::string("resultados/galeria/") + nombre + ".png";
        glFinish();
        guardarPNG(ruta, fbw, fbh);
        std::printf("[Galería] %s\n", ruta.c_str());
    };

    for (int vista = 0; vista < 4; ++vista) {
        bool espalda = vista >= 2;
        const std::vector<int>& ids = (vista % 2 == 0) ? estudiantes : docentes;
        auto figs = fila(ids, espalda ? 180.0f + 15.0f : 15.0f);
        // la cámara se aleja según el ancho de la fila para que entren todos
        float dist = std::max(5.1f, 0.86f * ids.size() * 0.95f + 0.8f);
        escena(r, per, figs, Vec3(0.3f, 1.0f + 0.03f * dist, dist), Vec3(0, 0.80f, 0), 30, 0, 0, fbw, fbh);
        etiquetas(per, figs, -0.10f);
        titulo(std::string(vista % 2 == 0 ? "ESTUDIANTES" : "DOCENTES") + (espalda ? " · vista posterior" : " · vista frontal"));
        guardar(vista == 0 ? "1_estudiantes_frente" : vista == 1 ? "2_docentes_frente" : vista == 2 ? "3_estudiantes_espalda" : "4_docentes_espalda");
    }

    // primeros planos de los rostros (cuadrícula 6×2)
    {
        glViewport(0, 0, fbw, fbh);
        glClearColor(0.15f, 0.17f, 0.2f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        int n = per.cantidad(), cols = 6, rows = (n + cols - 1) / cols;
        int cw = fbw / cols, ch = (fbh - 44) / rows;
        std::vector<std::pair<Vec3, int>> pos;
        for (int i = 0; i < n; ++i) {
            int cx = i % cols, cy = rows - 1 - i / cols;
            const ModeloPersona& m = per.modelo(i);
            std::vector<Figura> f = {{i, Vec3(), 20.0f, PosePersona()}};
            float hc = m.altura - 0.12f;
            escena(r, per, f, Vec3(0.12f, hc + 0.02f, 0.62f), Vec3(0, hc - 0.03f, 0), 30, cx * cw + 2, cy * ch + 2, cw - 4, ch - 4);
            pos.push_back({Vec3(cx * cw + cw / 2.0f, cy * ch + 12.0f, 0), i});
        }
        glViewport(0, 0, fbw, fbh);
        HUD::inicio2D(fbw, fbh);
        for (const auto& p : pos) {
            std::string d = per.modelo(p.second).descripcion;
            HUD::panel(p.first.x - 90, p.first.y - 6, 180, 24, Vec3(0, 0, 0), 0.55f);
            HUD::textoCentrado(p.first.x, p.first.y, d.substr(0, d.find(',')), HUD::FUENTE_NORMAL, Vec3(1, 1, 1));
        }
        HUD::fin2D();
        titulo("ROSTROS");
        guardar("5_rostros");
    }

    // poses: caminar, correr y agacharse cubriéndose
    {
        std::vector<Figura> f;
        const char* nombres[] = {"jugador", "estudiante", "jake", "perro", "pastor"};
        float x = -2.95f;
        int k = 0;
        for (const char* nm : nombres) {
            int id = per.buscar(nm);
            if (id < 0) continue;
            PosePersona p;
            if (k < 4)      { p.marcha = (k == 2) ? 1.7f : 1.0f; p.fase = 0.9f + k * 0.8f; }
            else if (k < 6) { p.marcha = 1.0f; p.fase = 2.4f + k; }
            else            { p.agachado = 1.0f; }
            float yaw = (k < 6) ? 90.0f : 35.0f + (k - 6) * 40.0f;
            f.push_back({id, Vec3(x, 0, (k >= 6) ? 0.3f : 0.0f), yaw, p});
            x += (k >= 5) ? 0.95f : 0.8f;
            ++k;
        }
        escena(r, per, f, Vec3(0.3f, 1.35f, 7.6f), Vec3(0.0f, 0.8f, 0), 30, 0, 0, fbw, fbh);
        etiquetas(per, f, -0.06f);
        titulo("POSES: caminar · correr · agacharse y cubrirse");
        guardar("6_poses");
        // primer plano de la protección
        std::vector<Figura> g;
        for (int i = 0; i < 3; ++i) {
            PosePersona p; p.agachado = 1.0f;
            int id = per.buscar(i == 0 ? "jugador" : i == 1 ? "estudiante" : "jake");
            g.push_back({id, Vec3(-1.0f + i * 1.0f, 0, 0), i * 70.0f + 20.0f, p});
        }
        escena(r, per, g, Vec3(0.5f, 1.2f, 4.2f), Vec3(0, 0.55f, 0), 30, 0, 0, fbw, fbh);
        etiquetas(per, g, -0.05f);
        titulo("AGÁCHATE, CÚBRETE Y SUJÉTATE");
        guardar("7_agachados");
    }
    glfwDestroyWindow(v);
    glfwTerminate();
    return 0;
}
