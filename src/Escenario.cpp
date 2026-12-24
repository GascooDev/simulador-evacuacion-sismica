// =====================================================================
//  Escenario.cpp — Construcción de la edificación, mobiliario y eventos
// =====================================================================
#include "Escenario.h"
#include "HUD.h"
#include "GL.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <utility>


static const Vec3 COLOR_MURO_EXT(0.88f, 0.84f, 0.74f);
static const Vec3 COLOR_MURO_INT(0.93f, 0.91f, 0.84f);
static const Vec3 COLOR_COLUMNA(0.66f, 0.66f, 0.64f);
static const Vec3 COLOR_CONCRETO(0.58f, 0.57f, 0.55f);
static const Vec3 VERDE_SEGURIDAD(0.05f, 0.62f, 0.26f);

// ---------------------------------------------------------------------
//  Muros con huecos. Cada hueco = (desde, hasta, tipo) con tipo 0 = puerta
//  (dintel desde 2.2 m) y 1 = ventana (alféizar 0–0.9 m, dintel desde 2.1 m)
// ---------------------------------------------------------------------
void Escenario::muroX(float z, float x0, float x1, std::vector<Vec3> huecos, const Vec3& color) {
    const float e = 0.1f;
    std::sort(huecos.begin(), huecos.end(), [](const Vec3& a, const Vec3& b) { return a.x < b.x; });
    float cursor = x0;
    for (const Vec3& h : huecos) {
        if (h.x > cursor) muros.push_back({AABB(Vec3(cursor, 0, z - e), Vec3(h.x, altura, z + e)), color});
        if (h.z < 0.5f) {
            muros.push_back({AABB(Vec3(h.x, 2.2f, z - e), Vec3(h.y, altura, z + e)), color});
        } else {
            muros.push_back({AABB(Vec3(h.x, 0, z - e), Vec3(h.y, 0.9f, z + e)), color});
            muros.push_back({AABB(Vec3(h.x, 2.1f, z - e), Vec3(h.y, altura, z + e)), color});
            ventanas.push_back({Vec3((h.x + h.y) * 0.5f, 1.5f, z), true, h.y - h.x, 1.2f});
            ventanasSolidas.push_back(AABB(Vec3(h.x, 0.9f, z - e), Vec3(h.y, 2.1f, z + e)));   // vidrio y marco
            {   // marco de aluminio: jambas, cabezal, alféizar, montante central y travesaño
                const Vec3 al(0.72f, 0.74f, 0.76f); const float d = 0.035f, m = (h.x + h.y) * 0.5f;
                for (const auto& b : {std::pair<float, float>{h.x, h.x + 0.05f}, {h.y - 0.05f, h.y}, {m - 0.025f, m + 0.025f}})
                    decoracion.push_back({AABB(Vec3(b.first, 0.9f, z - d), Vec3(b.second, 2.1f, z + d)), al});
                for (float y : {0.92f, 1.5f, 2.075f})
                    decoracion.push_back({AABB(Vec3(h.x, y - 0.025f, z - d), Vec3(h.y, y + 0.025f, z + d)), al});
            }
            decoracion.push_back({AABB(Vec3(h.x, 0.88f, z - e - 0.04f), Vec3(h.y, 0.92f, z + e + 0.04f)), Vec3(0.5f, 0.5f, 0.52f)});
        }
        cursor = h.y;
    }
    if (cursor < x1) muros.push_back({AABB(Vec3(cursor, 0, z - e), Vec3(x1, altura, z + e)), color});
}

void Escenario::muroZ(float x, float z0, float z1, std::vector<Vec3> huecos, const Vec3& color) {
    const float e = 0.1f;
    std::sort(huecos.begin(), huecos.end(), [](const Vec3& a, const Vec3& b) { return a.x < b.x; });
    float cursor = z0;
    for (const Vec3& h : huecos) {
        if (h.x > cursor) muros.push_back({AABB(Vec3(x - e, 0, cursor), Vec3(x + e, altura, h.x)), color});
        if (h.z < 0.5f) {
            muros.push_back({AABB(Vec3(x - e, 2.2f, h.x), Vec3(x + e, altura, h.y)), color});
        } else {
            muros.push_back({AABB(Vec3(x - e, 0, h.x), Vec3(x + e, 0.9f, h.y)), color});
            muros.push_back({AABB(Vec3(x - e, 2.1f, h.x), Vec3(x + e, altura, h.y)), color});
            ventanas.push_back({Vec3(x, 1.5f, (h.x + h.y) * 0.5f), false, h.y - h.x, 1.2f});
            ventanasSolidas.push_back(AABB(Vec3(x - e, 0.9f, h.x), Vec3(x + e, 2.1f, h.y)));   // vidrio y marco
            {   // marco de aluminio
                const Vec3 al(0.72f, 0.74f, 0.76f); const float d = 0.035f, m = (h.x + h.y) * 0.5f;
                for (const auto& b : {std::pair<float, float>{h.x, h.x + 0.05f}, {h.y - 0.05f, h.y}, {m - 0.025f, m + 0.025f}})
                    decoracion.push_back({AABB(Vec3(x - d, 0.9f, b.first), Vec3(x + d, 2.1f, b.second)), al});
                for (float y : {0.92f, 1.5f, 2.075f})
                    decoracion.push_back({AABB(Vec3(x - d, y - 0.025f, h.x), Vec3(x + d, y + 0.025f, h.y)), al});
            }
            decoracion.push_back({AABB(Vec3(x - e - 0.04f, 0.88f, h.x), Vec3(x + e + 0.04f, 0.92f, h.y)), Vec3(0.5f, 0.5f, 0.52f)});
        }
        cursor = h.y;
    }
    if (cursor < z1) muros.push_back({AABB(Vec3(x - e, 0, cursor), Vec3(x + e, altura, z1)), color});
}

// ---------------------------------------------------------------------
//  Parque: modelo a escala real + mapa de alturas y obstáculos
//  (parque.glb y parque_suelo.txt los genera herramientas/blender/exportar_parque.py)
// ---------------------------------------------------------------------
bool Escenario::cargarParque(Renderizador& r, const std::string& carpeta) {
    modeloParque = r.cargarModelo("parque", carpeta + "/parque.glb", 0, false);
    cargarSueloParque(carpeta);
    std::printf("[Parque] modelo %s, mapa %dx%d, %d obstáculos\n", modeloParque >= 0 ? "cargado" : "NO cargado",
                terreno.W, terreno.H, (int)obstaculosParque.size());
    return modeloParque >= 0;
}

// Mapa de alturas, agua y sólidos del parque (sin el modelo 3D: lo usan también las pruebas)
bool Escenario::cargarSueloParque(const std::string& carpeta) {
    std::ifstream f(carpeta + "/parque_suelo.txt");
    if (!f) { std::printf("[Parque] Falta %s/parque_suelo.txt\n", carpeta.c_str()); return false; }
    std::string linea;
    auto siguiente = [&]() { while (std::getline(f, linea)) if (!linea.empty() && linea[0] != '#') return true; return false; };
    if (!siguiente()) return false;
    std::istringstream cab(linea);
    cab >> terreno.x0 >> terreno.z0 >> terreno.tam >> terreno.W >> terreno.H;
    terreno.h.assign(terreno.W * terreno.H, 0.0f);
    terreno.tipo.assign(terreno.W * terreno.H, 0);
    for (int j = 0; j < terreno.H && siguiente(); ++j) {
        std::istringstream fila(linea);
        std::string v;
        for (int i = 0; i < terreno.W && (fila >> v); ++i) {
            int k = j * terreno.W + i;
            if (v == "W") terreno.tipo[k] = 1;
            else if (v == "X") terreno.tipo[k] = 2;
            else terreno.h[k] = (float)std::atof(v.c_str());
        }
    }
    // material por celda (filas "M ...") y sólidos: bancas, mesas, juegos y troncos
    obstaculosParque.clear(); aguaCajas.clear(); pinos.clear(); solidosParque.clear();
    terreno.material.clear();
    int filaMat = 0;
    while (siguiente()) {
        if (linea[0] == 'M' && linea.size() > 2) {
            if (terreno.material.empty()) terreno.material.assign(terreno.W * terreno.H, '-');
            for (int i = 0; i < terreno.W && i + 2 < (int)linea.size() && filaMat < terreno.H; ++i)
                terreno.material[filaMat * terreno.W + i] = linea[i + 2];
            ++filaMat;
            continue;
        }
        if (linea[0] != 'S') continue;
        std::istringstream ss(linea.substr(1));
        float x0, z0, x1, z1, alto;
        std::string nombre;
        if (!(ss >> x0 >> z0 >> x1 >> z1 >> alto)) continue;
        obstaculosParque.push_back(AABB(Vec3(x0, 0, z0), Vec3(x1, alto, z1)));
        solidosParque.push_back(obstaculosParque.back());
        if (ss >> nombre && nombre.rfind("tree", 0) == 0) {      // tronco: allí va un pino
            unsigned h = 0;
            for (char ch : nombre) h = h * 31u + (unsigned char)ch;   // variación fija por árbol
            pinos.push_back({Vec3((x0 + x1) * 0.5f, 0, (z0 + z1) * 0.5f), (float)(h % 360u), 0.85f + 0.3f * ((h / 360u) % 100u) / 100.0f});
        }
    }
    // barandas del puente: celdas de madera mucho más altas que el tablero vecino. En el
    // mapa figuran como "suelo" (a 0,9-1,3 m): se trepaba por ellas o se las saltaba
    std::vector<float> topeBaranda(terreno.W * terreno.H, 0.0f);
    if (!terreno.material.empty()) {
        std::vector<int> barandas;
        for (int j = 0; j < terreno.H; ++j)
            for (int i = 0; i < terreno.W; ++i) {
                int k = j * terreno.W + i;
                if (terreno.tipo[k] || terreno.material[k] != 'm') continue;
                const int di[4] = {1, -1, 0, 0}, dj[4] = {0, 0, 1, -1};
                for (int d = 0; d < 4; ++d) {
                    int a = i + di[d], b = j + dj[d];
                    if (a < 0 || b < 0 || a >= terreno.W || b >= terreno.H) continue;
                    int n = b * terreno.W + a;
                    if (!terreno.tipo[n] && terreno.material[n] == 'm' && terreno.h[n] < terreno.h[k] - 0.35f) { barandas.push_back(k); break; }
                }
            }
        for (int k : barandas) { terreno.tipo[k] = 3; topeBaranda[k] = terreno.h[k]; }
        if (!barandas.empty()) std::printf("[Parque] %d celdas de baranda en el puente\n", (int)barandas.size());
    }
    // las celdas de agua / no transitables se agrupan en tramos por fila → cajas
    for (int j = 0; j < terreno.H; ++j)
        for (int i = 0; i < terreno.W;) {
            int t = terreno.tipo[j * terreno.W + i];
            if (!t) { ++i; continue; }
            int i0 = i;
            while (i < terreno.W && terreno.tipo[j * terreno.W + i] == t) ++i;
            // la baranda llega 0,7 m sobre su borde: no se puede saltar
            float alto = 1.2f;
            for (int q = i0; q < i && t == 3; ++q) alto = std::max(alto, topeBaranda[j * terreno.W + q] + 0.7f);
            AABB c(Vec3(terreno.x0 + i0 * terreno.tam, 0, terreno.z0 + j * terreno.tam),
                   Vec3(terreno.x0 + i * terreno.tam, alto, terreno.z0 + (j + 1) * terreno.tam));
            obstaculosParque.push_back(c);
            if (t == 1) aguaCajas.push_back(c);
        }
    return true;
}

// ---------------------------------------------------------------------
//  Salón de clases (modelo classroom a escala 0,5 = tamaño real)
// ---------------------------------------------------------------------
static const float SX0 = -5.51f, SX1 = 5.51f, SZ0 = 19.5f, SZ1 = 30.74f, SZC = 25.12f;

void Escenario::construirEstructura() {
    muros.clear(); decoracion.clear(); salas.clear(); zonas.clear(); salidas.clear();
    ventanas.clear(); lamparas.clear(); flechas.clear(); arboles.clear(); soloColision.clear(); ventanasSolidas.clear();
    piso.clear(); techo.clear(); exterior.clear(); cerco.clear(); lucesEmergencia.clear();
    zonasEscombro.clear();

    // ---------------- muros: puerta A al sur (al parque), puerta B al este ----------------
    muroX(SZ0, SX0, SX1, {Vec3(-4.1f, -2.5f, 1), Vec3(1.2f, 2.8f, 0)}, COLOR_MURO_EXT);
    muroX(SZ1, SX0, SX1, {}, COLOR_MURO_EXT);
    muroZ(SX0, SZ0, SZ1, {}, COLOR_MURO_EXT);
    muroZ(SX1, SZ0, SZ1, {Vec3(20.6f, 22.0f, 1), Vec3(22.8f, 24.2f, 1), Vec3(27.4f, 29.0f, 0)}, COLOR_MURO_EXT);

    // ---------------- columnas (elementos estructurales) ----------------
    const float cols[][2] = {{SX0, SZ0}, {SX1, SZ0}, {SX0, SZ1}, {SX1, SZ1}, {0, SZ1}, {0, SZ0}, {SX1, 25.6f}};
    for (auto& c : cols)
        muros.push_back({AABB(Vec3(c[0] - 0.25f, 0, c[1] - 0.25f), Vec3(c[0] + 0.25f, altura, c[1] + 0.25f)), COLOR_COLUMNA});

    salas = {{"Aula", AABB(Vec3(SX0, 0, SZ0), Vec3(SX1, altura, SZ1))},
             {"Plaza", AABB(Vec3(-9.0f, 0, 16.6f), Vec3(9.0f, 3, SZ0))},
             {"Parque", AABB(Vec3(-20.4f, 0, -16.6f), Vec3(20.4f, 3, 16.6f))}};

    // ---------------- zonas seguras: junto a columnas, lejos de ventanas y estantes ----------------
    auto zona = [&](float x0, float z0, float x1, float z1, Vec3 cartel, int dir) {
        ZonaSegura zs;
        zs.area = AABB(Vec3(x0, 0, z0), Vec3(x1, 0.05f, z1));
        zs.sala = "Aula";
        zs.cartel = cartel; zs.dirCartel = dir;
        zonas.push_back(zs);
    };
    zona(-5.30f, 29.40f, -4.15f, 30.55f, Vec3(-4.72f, 1.9f, SZ1 - 0.12f), 3);
    zona( 0.27f, 29.40f,  1.42f, 30.55f, Vec3( 0.85f, 1.9f, SZ1 - 0.12f), 3);
    zona( 4.15f, 29.40f,  5.30f, 30.55f, Vec3( 4.72f, 1.9f, SZ1 - 0.12f), 3);
    zona(-5.30f, 19.70f, -4.15f, 20.85f, Vec3(-4.72f, 1.9f, SZ0 + 0.12f), 2);
    zona(-1.42f, 19.70f, -0.27f, 20.85f, Vec3(-0.85f, 1.9f, SZ0 + 0.12f), 2);
    zona( 4.15f, 25.90f,  5.30f, 27.05f, Vec3(SX1 - 0.12f, 1.9f, 26.47f), 1);

    // ---------------- salidas ----------------
    salidas.push_back({"Puerta A (sur)", AABB(Vec3(1.2f, 0, SZ0 - 0.4f), Vec3(2.8f, 3, SZ0 + 0.4f)), Vec3(2.0f, 2.55f, SZ0 + 0.13f), 2, Vec3(2.0f, 0, 17.8f)});
    salidas.push_back({"Puerta B (este)", AABB(Vec3(SX1 - 0.4f, 0, 27.4f), Vec3(SX1 + 0.4f, 3, 29.0f)), Vec3(SX1 - 0.13f, 2.55f, 28.2f), 1, Vec3(7.2f, 0, 28.2f)});
    decoracion.push_back({AABB(Vec3(1.2f, 0, SZ0 - 0.12f), Vec3(2.8f, 0.02f, SZ0 + 0.12f)), VERDE_SEGURIDAD});
    decoracion.push_back({AABB(Vec3(SX1 - 0.12f, 0, 27.4f), Vec3(SX1 + 0.12f, 0.02f, 29.0f)), VERDE_SEGURIDAD});
    // marcos de las puertas (no colisionan) y puertas dobles que abren hacia afuera
    const Vec3 marco(0.28f, 0.22f, 0.18f);
    decoracion.push_back({AABB(Vec3(1.12f, 0, SZ0 - 0.13f), Vec3(1.2f, 2.26f, SZ0 + 0.13f)), marco});
    decoracion.push_back({AABB(Vec3(2.8f, 0, SZ0 - 0.13f), Vec3(2.88f, 2.26f, SZ0 + 0.13f)), marco});
    decoracion.push_back({AABB(Vec3(1.12f, 2.2f, SZ0 - 0.13f), Vec3(2.88f, 2.28f, SZ0 + 0.13f)), marco});
    decoracion.push_back({AABB(Vec3(SX1 - 0.13f, 0, 27.32f), Vec3(SX1 + 0.13f, 2.26f, 27.4f)), marco});
    decoracion.push_back({AABB(Vec3(SX1 - 0.13f, 0, 29.0f), Vec3(SX1 + 0.13f, 2.26f, 29.08f)), marco});
    decoracion.push_back({AABB(Vec3(SX1 - 0.13f, 2.2f, 27.32f), Vec3(SX1 + 0.13f, 2.28f, 29.08f)), marco});
    puertas.clear();
    puertas.push_back({Vec3(1.2f, 0, SZ0 - 0.1f), Vec3(1, 0, 0), Vec3(0, 0, -1)});      // puerta A, hoja izquierda
    puertas.push_back({Vec3(2.8f, 0, SZ0 - 0.1f), Vec3(-1, 0, 0), Vec3(0, 0, -1)});     // puerta A, hoja derecha
    puertas.push_back({Vec3(SX1 + 0.1f, 0, 27.4f), Vec3(0, 0, 1), Vec3(1, 0, 0)});      // puerta B
    puertas.push_back({Vec3(SX1 + 0.1f, 0, 29.0f), Vec3(0, 0, -1), Vec3(1, 0, 0)});

    // ---------------- luminarias colgantes (modelo del classroom, osciladores) ----------------
    auto lamp = [&](float x, float z) { Lampara l; l.anclaje = Vec3(x, altura, z); l.L = 1.4f; lamparas.push_back(l); };
    for (float x : {-2.6f, 0.4f, 3.2f}) { lamp(x, 22.6f); lamp(x, 27.6f); }

    // ---------------- luces de emergencia (tras el corte de energía) ----------------
    Vec3 ce(0.80f, 0.82f, 0.72f);
    for (Vec3 p : {Vec3(2.0f, 3.2f, SZ0 + 0.2f), Vec3(SX1 - 0.2f, 3.2f, 28.2f), Vec3(-3.0f, 3.6f, SZ1 - 0.2f),
                   Vec3(3.0f, 3.6f, SZ1 - 0.2f), Vec3(SX0 + 0.2f, 3.6f, 21.0f)})
        lucesEmergencia.push_back({p, ce * 0.7f});

    // ---------------- piso, techo y exterior ----------------
    piso.push_back({AABB(Vec3(SX0, -0.2f, SZ0), Vec3(SX1, 0, SZ1)), Vec3(0.80f, 0.78f, 0.74f)});
    techo.push_back({AABB(Vec3(SX0 - 0.1f, altura, SZ0 - 0.1f), Vec3(SX1 + 0.1f, altura + 0.06f, SZ1 + 0.1f)), Vec3(1.0f, 1.0f, 0.98f)});
    // césped alrededor del parque (el parque trae su propio terreno)
    const Vec3 cesped(0.33f, 0.55f, 0.24f);
    const float PX0 = -20.41f, PX1 = 20.41f, PZ0 = -16.61f, PZ1 = 16.61f;
    exterior.push_back({AABB(Vec3(-24, -0.3f, -20), Vec3(24, -0.01f, PZ0)), cesped});
    exterior.push_back({AABB(Vec3(-24, -0.3f, PZ1), Vec3(24, -0.01f, 36)), cesped});
    exterior.push_back({AABB(Vec3(-24, -0.3f, PZ0), Vec3(PX0, -0.01f, PZ1)), cesped});
    exterior.push_back({AABB(Vec3(PX1, -0.3f, PZ0), Vec3(24, -0.01f, PZ1)), cesped});
    // plaza frente al salón y vereda del lado este (concreto)
    cerco.push_back({AABB(Vec3(-9.0f, -0.2f, PZ1), Vec3(9.0f, -0.005f, SZ0)), Vec3(0.72f, 0.71f, 0.68f)});
    cerco.push_back({AABB(Vec3(SX1, -0.2f, SZ0), Vec3(8.4f, -0.005f, 30.5f)), Vec3(0.72f, 0.71f, 0.68f)});
    // cerco perimétrico
    Vec3 cc(0.18f, 0.32f, 0.22f);
    muros.push_back({AABB(Vec3(-24.1f, 0, -20.1f), Vec3(24.1f, 1.2f, -19.9f)), cc});
    muros.push_back({AABB(Vec3(-24.1f, 0, 35.9f), Vec3(24.1f, 1.2f, 36.1f)), cc});
    muros.push_back({AABB(Vec3(-24.1f, 0, -20.1f), Vec3(-23.9f, 1.2f, 36.1f)), cc});
    muros.push_back({AABB(Vec3(23.9f, 0, -20.1f), Vec3(24.1f, 1.2f, 36.1f)), cc});

    // árboles de otoño en la plaza y junto a la vereda este (la copa, de ~7 m, no
    // atraviesa los muros); el tronco es un sólido para personas y escombros
    arbolesOtono = {{Vec3(-9.5f, 0, 17.5f), 0}, {Vec3(9.8f, 0, 17.2f), 70},
                    {Vec3(9.8f, 0, 26.0f), 150}, {Vec3(-9.8f, 0, 27.5f), 220}};
    for (const auto& a : arbolesOtono) {
        float r = a.yaw * PI_F / 180.0f;   // el tronco está a (0,19; -0,07) del centro del modelo
        Vec3 t = a.pos + Vec3(0.19f * std::cos(r) - 0.07f * std::sin(r), 0, -0.19f * std::sin(r) - 0.07f * std::cos(r));
        soloColision.push_back(AABB(t - Vec3(0.3f, 0, 0.3f), t + Vec3(0.3f, 3.0f, 0.3f)));
    }

    // escombros: dentro del salón y en franjas junto a las fachadas (caída de elementos)
    zonasEscombro.push_back(AABB(Vec3(SX0 + 0.6f, 0, SZ0 + 0.6f), Vec3(SX1 - 0.6f, 0, SZ1 - 0.6f)));
    zonasEscombro.push_back(AABB(Vec3(SX0, 0, SZ0 - 1.4f), Vec3(SX1, 0, SZ0 - 0.4f)));
    zonasEscombro.push_back(AABB(Vec3(SX1 + 0.4f, 0, SZ0), Vec3(SX1 + 1.4f, 0, SZ1)));

    // estacionamiento al este de la plaza con dos autos (sólidos para personas y escombros)
    cerco.push_back({AABB(Vec3(11.0f, -0.2f, 16.6f), Vec3(19.0f, -0.005f, 26.0f)), Vec3(0.30f, 0.30f, 0.32f)});
    autos = {{Vec3(13.2f, 0, 21.4f), 0}, {Vec3(16.6f, 0, 20.8f), 180}};
    for (auto& a : autos) {
        a.idxSolo = (int)soloColision.size();
        soloColision.push_back(AABB(a.pos + Vec3(-0.95f, 0, -2.3f), a.pos + Vec3(0.95f, 1.45f, 2.3f)));
    }

    // peligros exteriores → punto de reunión → postes (que respetan su radio libre)
    cablePos = Vec3(-2.2f, 0, 12.6f);
    elegirPuntoReunion();
    colocarPostes();

    iniciosJugador.clear();
}

// ---------------------------------------------------------------------
//  Mobiliario del classroom como cuerpos rígidos (dormidos hasta el sismo)
//  aula_muebles.txt: tipo archivo cx cz y0 giro ancho alto fondo
// ---------------------------------------------------------------------
void Escenario::poblar(MundoFisico& f, Renderizador& r, unsigned semilla) {
    postesRecostados = 0;
    fijarSemilla(semilla);
    f.limpiar();
    f.estaticos.clear();
    for (const auto& m : muros) f.estaticos.push_back(m.caja);
    for (const auto& c : soloColision) f.estaticos.push_back(c);
    f.prepararEstaticos();
    f.obstaculosPersonas = obstaculosParque;
    f.obstaculosPersonas.insert(f.obstaculosPersonas.end(), ventanasSolidas.begin(), ventanasSolidas.end());
    idxHojas = f.obstaculosPersonas.size();
    f.obstaculosPersonas.resize(idxHojas + puertas.size() * TRAMOS_HOJA);
    f.terreno = terreno.vacio() ? nullptr : &terreno;
    modeloLampara = r.modelo("lampara");
    modeloArbol = r.modelo("arbol_otono");
    modeloPino = r.modelo("pino");
    modeloAuto = r.modelo("auto");
    modeloPizarra = r.modelo("pizarra");

    // mitad en espacio del modelo (ancho, alto, fondo) → se rota con yaw
    auto mueble = [&](int tipo, int modelo, float x, float z, Vec3 m, float yaw, float masa, float mu,
                      Vec3 color, bool volcable, float base = 0.0f) {
        CuerpoRigido b;
        bool girado = std::fabs(std::fmod(std::fabs(yaw), 180.0f) - 90.0f) < 1.0f;
        b.mitad = girado ? Vec3(m.z, m.y, m.x) : m;
        b.pos = Vec3(x, base + b.mitad.y + 0.001f, z);
        b.tipo = tipo; b.modelo = modelo; b.yaw = yaw; b.masa = masa; b.mu = mu; b.color = color;
        b.puedeVolcar = volcable; b.apoyado = true; b.dormido = true; b.soporte = -1;
        return f.agregar(b);
    };
    const Vec3 madera(0.6f, 0.42f, 0.25f);
    const int mSilla = r.modelo("silla"), mMesa = r.modelo("mesa"), mEstante = r.modelo("estante"),
              mEscritorio = r.modelo("escritorio"), mTaburete = r.modelo("taburete");
    const Vec3 mSillaMitad(0.275f, 0.43f, 0.355f), mEstanteMitad(0.127f, 1.0f, 0.52f);

    iniciosAgentes.clear();
    std::ifstream fm(rutaMuebles);
    std::string linea;
    int nTaburetes = 0;
    while (std::getline(fm, linea)) {
        if (linea.empty() || linea[0] == '#') continue;
        std::istringstream ss(linea);
        std::string tipo, archivo;
        float cx, cz, y0, giro, an, al, fo;
        if (!(ss >> tipo >> archivo >> cx >> cz >> y0 >> giro >> an >> al >> fo)) continue;
        float x = cx, z = cz + SZC;
        Vec3 mitad(an / 2, al / 2, fo / 2);
        if (tipo == "mesa") {
            mueble(T_MESA, mMesa, x, z, mitad, giro, 35, 0.4f, madera, false);
            // dos sillas por mesa (modelo classroom_chair), mirando a la pizarra (-x)
            for (float dz : {-0.42f, 0.42f}) {
                mueble(T_PUPITRE, mSilla, x + 0.78f, z + dz, mSillaMitad, -90, 6, 0.35f, madera, false);
                iniciosAgentes.push_back(Vec3(x + 0.78f, 0, z + dz));
            }
        } else if (tipo == "pizarra") {
            pizarraCentro = Vec3(x, y0 + al / 2, z); pizarraMitad = Vec3(an / 2, al / 2, fo / 2);
        } else if (tipo == "escritorio") {
            mueble(T_MOSTRADOR, mEscritorio, x + 0.8f, z, mitad, giro, 70, 0.5f, madera, false);
        } else if (tipo == "taburete") {        // se reubican junto al muro norte (libera la zona segura SO)
            mueble(T_CAJA, mTaburete, -1.0f - 0.45f * nTaburetes++, SZ1 - 0.45f, mitad, 0, 8, 0.4f, madera, true);
        }
        // "silla" (la del classroom) se reemplaza por classroom_chair; "lampara" se usa en las luminarias
    }
    // estantes con libros (pueden volcar): muro norte y muro oeste
    mueble(T_ESTANTE, mEstante, 2.75f, SZ1 - 0.25f, mEstanteMitad, 90, 60, 0.5f, madera, true);
    mueble(T_ESTANTE, mEstante, -3.2f, SZ1 - 0.25f, mEstanteMitad, 90, 60, 0.5f, madera, true);
    mueble(T_ESTANTE, mEstante, SX0 + 0.25f, 21.55f, mEstanteMitad, 0, 60, 0.5f, madera, true);
    iniciosAgentes.insert(iniciosAgentes.begin(), Vec3(-4.3f, 0, 24.3f));   // el docente, junto a la pizarra

    // estado del evento
    for (auto& v : ventanas) v.rota = false;
    for (auto& l : lamparas) { l.ux = l.uz = l.vx = l.vz = 0; l.caida = false; l.encendida = true; l.fragil = false; }
    for (int k = 0; k < 2; ++k) lamparas[aleatorioEntero(0, (int)lamparas.size() - 1)].fragil = true;
    for (auto& z : zonas) z.ocupacion = 0;
    particulas.clear(); sonidos.clear(); idxBloqueo.clear();
    corteEnergia = false; bloqueoCreado = false; panelSobreJugador = false;
    escombrosCreados = 0; tProximoEscombro = 5.0f;
    bloqueo = aleatorioEntero(0, 1);
    bloqueoPos = bloqueo == 0 ? Vec3(2.0f, 0, SZ0 + 0.6f) : Vec3(SX1 - 0.6f, 0, 28.2f);

    // ---- peligros según la dificultad ----
    avisos.clear(); vidrios.clear(); montonesPos.clear();
    vigaCreada = false; cableActivo = false; tProximoDirigido = 3.0f; tChispa = 0;
    const int libre = 1 - bloqueo;                  // la salida que queda abierta
    // montones: primero el del pasillo interior hacia la salida libre (obliga a saltar),
    // luego frente a esa salida, en la plaza, la vereda y el parque
    std::vector<Vec3> candidatos = {
        // (el de la puerta B va en el pasillo este, lejos del vano donde puede caer la viga)
        libre == 0 ? Vec3(2.0f, 0, 21.55f) : Vec3(4.65f, 0, 24.9f),
        libre == 0 ? Vec3(2.0f, 0, 17.6f) : Vec3(7.0f, 0, 28.2f),
        Vec3(-2.6f, 0, 17.7f), Vec3(6.9f, 0, 23.2f), Vec3(-3.0f, 0, 9.0f), Vec3(-5.0f, 0, -3.0f)};
    for (int i = 0; i < std::min(dif.montones, (int)candidatos.size()); ++i) montonesPos.push_back(candidatos[i]);
    // poste de alumbrado caído en el parque: el cable queda energizado
    cablePos = Vec3(-2.2f, 0, 12.6f);
    radioCable = 0.9f;
    // postes que pueden caer con el sismo o la réplica (≈ 45 %, según la semilla)
    for (auto& p : postes) {
        p.cayendo = p.caido = p.golpeo = p.recostado = false; p.theta = p.omega = 0; p.tAviso = -1; p.golpes = 0;
        p.fragil = aleatorio(0, 1) < (dif.nivel == DIF_BASICO ? 0.3f : dif.nivel == DIF_AVANZADO ? 0.7f : 0.5f);
    }
    for (auto& a : autos) { a.alarma = false; a.destruido = false; }
    // el poste más cercano al estacionamiento cae sobre un auto en cada partida
    relojPostes = 0;
    {
        int mejor = -1, auto_ = -1;
        float dmin = 1e9f;
        for (int i = 0; i < (int)postes.size(); ++i) {
            postes[i].sobreAuto = -1; postes[i].tProgramado = -1;
            for (int k = 0; k < (int)autos.size(); ++k) {
                float d = distanciaXZ(postes[i].base, autos[k].pos);
                if (d < dmin) { dmin = d; mejor = i; auto_ = k; }
            }
        }
        if (mejor >= 0 && dmin < postes[mejor].altura - 0.8f) {
            Poste& p = postes[mejor];
            p.fragil = true; p.sobreAuto = auto_; p.tProgramado = aleatorio(6.0f, 14.0f);
            std::printf("[Escenario] El poste en (%.1f, %.1f) caerá sobre el auto a %.1f m (a los %.0f s del sismo)\n",
                        p.base.x, p.base.z, dmin, p.tProgramado);
        } else std::printf("[Escenario] Ningún poste alcanza a los autos (el más cercano a %.1f m)\n", dmin);
    }
    // abiertas al construir la grilla de navegación; Sesion las cierra después
    puertasCerradas = puertasAbriendo = false;
    for (auto& p : puertas) { p.theta = 1.75f; p.omega = 0; }
    colisionPuertas(f);
    tProximaTeja = 4.0f;
}

void Escenario::prepararRender(Renderizador& r) {
    loteMuros   = r.crearLote(muros, true);
    lotePiso    = r.crearLote(piso);
    loteTecho   = r.crearLote(techo);
    loteExterior= r.crearLote(exterior);
    loteDecor   = r.crearLote(decoracion);
    loteCerco   = r.crearLote(cerco);
    construirTejado(r);
}

// Techo a dos aguas: cumbrera a lo largo de z, aleros de 0,7 m. Se arma con
// cuadriláteros propios (normales inclinadas) en lugar de cajas.
void Escenario::construirTejado(Renderizador& r) {
    std::vector<float> tejas, bajo;
    auto tri = [](std::vector<float>& d, Vec3 a, Vec3 b, Vec3 c, Vec3 col) {
        Vec3 n = normalizar(cruz(b - a, c - a));
        for (const Vec3& v : {a, b, c}) d.insert(d.end(), {v.x, v.y, v.z, n.x, n.y, n.z, col.x, col.y, col.z});
    };
    auto cuad = [&](std::vector<float>& d, Vec3 a, Vec3 b, Vec3 c, Vec3 e, Vec3 col) { tri(d, a, b, c, col); tri(d, a, c, e, col); };
    const Vec3 arcilla(0.66f, 0.30f, 0.18f), alero(0.62f, 0.58f, 0.52f);
    const float x = xAlero, y0 = yAlero, y1 = yCumbrera, z0 = zAlero0, z1 = zAlero1, e = 0.12f;
    // faldones (cara superior con tejas) — orden antihorario visto desde arriba
    cuad(tejas, Vec3(-x, y0, z1), Vec3(-x, y0, z0), Vec3(0, y1, z0), Vec3(0, y1, z1), arcilla);
    cuad(tejas, Vec3(x, y0, z0), Vec3(x, y0, z1), Vec3(0, y1, z1), Vec3(0, y1, z0), arcilla);
    // cara inferior del alero y frentes (cantos)
    cuad(bajo, Vec3(-x, y0 - e, z0), Vec3(-x, y0 - e, z1), Vec3(0, y1 - e, z1), Vec3(0, y1 - e, z0), alero);
    cuad(bajo, Vec3(x, y0 - e, z1), Vec3(x, y0 - e, z0), Vec3(0, y1 - e, z0), Vec3(0, y1 - e, z1), alero);
    for (float s : {-1.0f, 1.0f}) {
        cuad(bajo, Vec3(s * x, y0 - e, z0), Vec3(s * x, y0, z0), Vec3(s * x, y0, z1), Vec3(s * x, y0 - e, z1), alero);
        cuad(bajo, Vec3(s * x, y0 - e, z1), Vec3(s * x, y0, z1), Vec3(s * x, y0, z0), Vec3(s * x, y0 - e, z0), alero);
    }
    for (float zz : {z0, z1})
        for (float s : {-1.0f, 1.0f}) {
            cuad(bajo, Vec3(s * x, y0 - e, zz), Vec3(0, y1 - e, zz), Vec3(0, y1, zz), Vec3(s * x, y0, zz), alero);
            cuad(bajo, Vec3(s * x, y0, zz), Vec3(0, y1, zz), Vec3(0, y1 - e, zz), Vec3(s * x, y0 - e, zz), alero);
        }
    // hastiales sobre los muros sur y norte (desde el remate del muro hasta la cara
    // inferior del techo) y frisos en los muros largos: el techo no queda flotando
    auto bajoTecho = [&](float xx) { return y0 - e + (y1 - y0) * (1.0f - std::fabs(xx) / x) - 0.01f; };
    const float xm = SX1 + 0.1f, ym = altura - 0.02f, yb = bajoTecho(xm);
    for (float zz : {SZ0 - 0.1f, SZ1 + 0.1f}) {
        Vec3 a(-xm, ym, zz), b(xm, ym, zz), c(xm, yb, zz), d(0, bajoTecho(0), zz), f2(-xm, yb, zz);
        for (int lado = 0; lado < 2; ++lado) {
            if (lado == 0) { tri(bajo, a, b, c, COLOR_MURO_EXT); tri(bajo, a, c, d, COLOR_MURO_EXT); tri(bajo, a, d, f2, COLOR_MURO_EXT); }
            else           { tri(bajo, b, a, c, COLOR_MURO_EXT); tri(bajo, c, a, d, COLOR_MURO_EXT); tri(bajo, d, a, f2, COLOR_MURO_EXT); }
        }
    }
    for (float sx : {-1.0f, 1.0f}) {
        Vec3 a(sx * xm, ym, SZ0 - 0.1f), b(sx * xm, ym, SZ1 + 0.1f), c(sx * xm, yb, SZ1 + 0.1f), d(sx * xm, yb, SZ0 - 0.1f);
        cuad(bajo, a, b, c, d, COLOR_MURO_EXT); cuad(bajo, b, a, d, c, COLOR_MURO_EXT);
    }
    // cumbrera
    std::vector<CajaColor> cumbrera = {{AABB(Vec3(-0.12f, y1 - 0.02f, z0), Vec3(0.12f, y1 + 0.08f, z1)), arcilla * 0.8f}};
    Malla mc = r.crearLote(cumbrera);
    loteTejado = r.subirMalla(tejas, true);
    loteBajoTejado = r.subirMalla(bajo, true);
    loteCumbrera = mc;
}

// Teja que se desprende del alero: pieza delgada de arcilla con impulso hacia afuera
void Escenario::soltarTeja(MundoFisico& f, const Vec3& p, const Vec3& vel) {
    CuerpoRigido b;
    b.tipo = T_TEJA;
    b.mitad = Vec3(aleatorio(0.13f, 0.17f), 0.02f, aleatorio(0.18f, 0.22f));
    b.pos = p; b.vel = vel;
    b.masa = 2.5f; b.mu = 0.6f; b.rest = 0.15f; b.color = Vec3(0.66f, 0.30f, 0.18f) * aleatorio(0.85f, 1.1f);
    b.dormido = false; b.apoyado = false;
    f.agregar(b);
}

// ---------------------------------------------------------------------
//  Oscilador armónico forzado de un grado de libertad (Chopra, 2017):
//     m·u'' + c·u' + k·u = -m·a_g(t)  →  u'' + 2ζω·u' + ω²·u = -a_g(t)
//  Las luminarias colgantes son péndulos: ω = √(g/L).
// ---------------------------------------------------------------------
AABB Escenario::prepararPruebaMuros(MundoFisico& f, int puertaBloqueada) {
    construirEstructura();
    f.limpiar();
    f.estaticos.clear();
    for (const auto& m : muros) f.estaticos.push_back(m.caja);
    for (const auto& c : soloColision) f.estaticos.push_back(c);     // troncos, autos, postes
    f.prepararEstaticos();
    f.obstaculosPersonas = ventanasSolidas;
    idxHojas = f.obstaculosPersonas.size();
    f.obstaculosPersonas.resize(idxHojas + puertas.size() * TRAMOS_HOJA);
    for (auto& p : puertas) { p.theta = 1.4f; p.omega = 0; }       // el peor caso: en el tope
    colisionPuertas(f);
    puertasCerradas = puertasAbriendo = false;
    idxBloqueo.clear();
    bloqueo = puertaBloqueada;
    bloqueoPos = bloqueo == 0 ? Vec3(2.0f, 0, SZ0 + 0.6f) : Vec3(SX1 - 0.6f, 0, 28.2f);
    crearBloqueo(f);
    for (auto& b : f.cuerpos) { b.dormido = true; b.apoyado = true; }   // quietos durante la prueba
    return AABB(Vec3(SX0, 0, SZ0), Vec3(SX1, altura, SZ1));
}

// Cajas de colisión de las hojas de puerta (para las personas), según su ángulo actual
void Escenario::colisionPuertas(MundoFisico& f) const {
    if (f.obstaculosPersonas.size() < idxHojas + puertas.size() * TRAMOS_HOJA) return;
    for (size_t k = 0; k < puertas.size(); ++k) {
        const Puerta& p = puertas[k];
        Vec3 d = p.cerrada * std::cos(p.theta) + p.afuera * std::sin(p.theta);
        for (int t = 0; t < TRAMOS_HOJA; ++t) {
            Vec3 c = p.bisagra + d * (p.ancho * (t + 0.5f) / TRAMOS_HOJA);
            const float m = 0.5f * p.ancho / TRAMOS_HOJA + 0.03f;
            f.obstaculosPersonas[idxHojas + k * TRAMOS_HOJA + t] = AABB(Vec3(c.x - m, 0, c.z - m), Vec3(c.x + m, 2.17f, c.z + m));
        }
    }
}

void Escenario::cerrarPuertas(MundoFisico& f) {
    puertasCerradas = true;
    puertasAbriendo = false;
    for (auto& p : puertas) { p.theta = 0; p.omega = 0; }
    colisionPuertas(f);
}

void Escenario::abrirPuertas() {
    if (!puertasCerradas) return;
    puertasCerradas = false;
    puertasAbriendo = true;
}

std::vector<AABB> Escenario::hojasCerradas(const MundoFisico& f) const {
    if (!puertasCerradas || f.obstaculosPersonas.size() < idxHojas + puertas.size() * TRAMOS_HOJA) return {};
    return std::vector<AABB>(f.obstaculosPersonas.begin() + idxHojas,
                             f.obstaculosPersonas.begin() + idxHojas + puertas.size() * TRAMOS_HOJA);
}

int Escenario::puertaCerradaEn(const Vec3& p) const {
    if (!puertasCerradas) return -1;
    for (int k = 0; k < (int)salidas.size(); ++k)
        if (salidas[k].umbral.inflado(0.15f).contieneXZ(p)) return k;
    return -1;
}

void Escenario::moverPuertas(float dt, const Vec3& aSuelo) {
    if (puertasCerradas) return;
    // puertas abiertas: oscilan alrededor de 100° empujadas por la aceleración del suelo
    bool todas = true;
    for (auto& p : puertas) {
        float empuje = punto(aSuelo, p.cerrada * -std::sin(p.theta) + p.afuera * std::cos(p.theta));
        // al abrirse, más amortiguada: gira hasta el retenedor sin golpear el muro
        p.omega += (-6.0f * (p.theta - 1.75f) - (puertasAbriendo ? 4.0f : 1.2f) * p.omega - empuje * 0.9f) * dt;
        p.theta += p.omega * dt;
        // tope: la hoja no vuelve a cerrarse sobre el vano (bisagra con retenedor a ~80°)
        const float tope = puertasAbriendo ? 0.0f : 1.4f;
        if (p.theta < tope) { p.theta = tope; p.omega = std::fabs(p.omega) * 0.3f; }
        if (p.theta > 2.9f) { p.theta = 2.9f; p.omega = -std::fabs(p.omega) * 0.3f; }
        if (p.theta < 1.4f) todas = false;
    }
    if (todas) puertasAbriendo = false;
}

void Escenario::pasoFisico(float dt, const Vec3& aSuelo) {
    moverPuertas(dt, aSuelo);
    const float zeta = 0.04f;
    for (auto& l : lamparas) {
        if (l.caida) continue;
        float w = std::sqrt(GRAV / l.L);
        l.vx += (-2 * zeta * w * l.vx - w * w * l.ux - aSuelo.x) * dt;
        l.vz += (-2 * zeta * w * l.vz - w * w * l.uz - aSuelo.z) * dt;
        l.ux += l.vx * dt;
        l.uz += l.vz * dt;
    }
}

void Escenario::polvoEn(const Vec3& p, int n, float radio) {
    for (int i = 0; i < n && particulas.size() < 4000; ++i) {
        Particula q;
        q.p = p + Vec3(aleatorio(-radio, radio), aleatorio(0, 0.4f), aleatorio(-radio, radio));
        q.v = Vec3(aleatorio(-0.8f, 0.8f), aleatorio(0.1f, 0.6f), aleatorio(-0.8f, 0.8f));
        q.vida = q.vidaMax = aleatorio(1.5f, 3.0f);
        q.tam = aleatorio(4, 8);
        q.color = Vec3(0.62f, 0.58f, 0.52f);
        q.tipo = 1;
        particulas.push_back(q);
    }
}

void Escenario::soltarEscombro(MundoFisico& f, const Vec3& p, int tipo) {
    CuerpoRigido b;
    b.tipo = tipo;
    if (tipo == T_PLANCHA) {          // plancha de falso techo
        b.mitad = Vec3(0.30f, 0.015f, 0.30f); b.masa = 4; b.color = Vec3(0.92f, 0.92f, 0.88f);
    } else {
        b.mitad = Vec3(aleatorio(0.12f, 0.22f), aleatorio(0.09f, 0.15f), aleatorio(0.12f, 0.22f));
        b.masa = 25; b.color = COLOR_CONCRETO;
    }
    b.pos = Vec3(p.x, altura - b.mitad.y - 0.02f, p.z);
    b.mu = 0.7f; b.rest = 0.15f; b.dormido = false; b.apoyado = false;
    f.agregar(b);
    for (int i = 0; i < 25; ++i) {
        Particula q;
        q.p = Vec3(p.x + aleatorio(-0.4f, 0.4f), altura - 0.05f, p.z + aleatorio(-0.4f, 0.4f));
        q.v = Vec3(aleatorio(-0.2f, 0.2f), aleatorio(-1.5f, -0.3f), aleatorio(-0.2f, 0.2f));
        q.vida = q.vidaMax = aleatorio(1.0f, 2.5f); q.tam = 3; q.color = Vec3(0.7f, 0.68f, 0.62f); q.tipo = 0;
        particulas.push_back(q);
    }
}

// Colapso del cielo raso frente a una de las dos puertas (activa CU-10):
// una losa de ~1,1 m de alto que no se puede saltar obliga a usar la otra salida.
void Escenario::crearBloqueo(MundoFisico& f) {
    auto pieza = [&](int tipo, Vec3 p, Vec3 m, float masa, Vec3 col) {
        CuerpoRigido b;
        b.tipo = tipo; b.pos = p; b.mitad = m; b.masa = masa; b.mu = 0.8f; b.rest = 0.05f;
        b.color = col; b.dormido = false; b.apoyado = false;
        idxBloqueo.push_back(f.agregar(b));
    };
    const Vec3 c = bloqueoPos;
    const bool sur = bloqueo == 0;
    Vec3 losa = sur ? Vec3(1.05f, 0.55f, 0.5f) : Vec3(0.5f, 0.55f, 1.05f);
    pieza(T_VIGA, Vec3(c.x, 0.56f, c.z), losa, 900, COLOR_CONCRETO * 0.9f);
    pieza(T_VIGA, Vec3(c.x, altura - 0.3f, c.z), sur ? Vec3(1.0f, 0.2f, 0.22f) : Vec3(0.22f, 0.2f, 1.0f), 300, COLOR_CONCRETO);
    pieza(T_ESCOMBRO, c + Vec3(sur ? -0.7f : -0.5f, 2.6f, sur ? 0.5f : -0.7f), Vec3(0.30f, 0.22f, 0.30f), 70, COLOR_CONCRETO * 0.95f);
    pieza(T_ESCOMBRO, c + Vec3(sur ? 0.7f : -0.4f, 2.7f, sur ? 0.4f : 0.7f), Vec3(0.28f, 0.20f, 0.32f), 70, COLOR_CONCRETO * 1.05f);
    pieza(T_PLANCHA, c + Vec3(0.1f, altura - 0.1f, 0), Vec3(0.55f, 0.02f, 0.62f), 8, Vec3(0.92f, 0.92f, 0.88f));
    polvoEn(Vec3(c.x, 1.5f, c.z), 120, 1.0f);
    sonidos.push_back({S_DERRUMBE, 1.0f, Vec3(c.x, 1.5f, c.z)});
}

// Montón de escombros sobre el piso: ~0,45 m de alto (más que un escalón:
// hay que saltarlo o rodearlo). Los ocupantes lo trepan despacio.
void Escenario::crearMonton(MundoFisico& f, const Vec3& p, float ancho, float largo) {
    int nx = std::max(1, (int)(ancho / 0.42f)), nz = std::max(1, (int)(largo / 0.42f));
    for (int i = 0; i < nx; ++i)
        for (int k = 0; k < nz; ++k) {
            CuerpoRigido b;
            b.tipo = T_ESCOMBRO;
            b.mitad = Vec3(aleatorio(0.17f, 0.23f), aleatorio(0.13f, 0.19f), aleatorio(0.17f, 0.23f));
            float x = p.x - ancho / 2 + (i + 0.5f) * ancho / nx + aleatorio(-0.04f, 0.04f);
            float z = p.z - largo / 2 + (k + 0.5f) * largo / nz + aleatorio(-0.04f, 0.04f);
            b.pos = Vec3(x, b.mitad.y + 0.001f, z);
            b.masa = 40; b.mu = 0.8f; b.rest = 0.05f; b.color = COLOR_CONCRETO * aleatorio(0.85f, 1.1f);
            b.dormido = true; b.apoyado = true; b.soporte = -1;
            int base = f.agregar(b);
            if ((i + k) % 2 == 0) {                       // segunda capa sobre algunos bloques
                CuerpoRigido c = b;
                c.mitad = Vec3(aleatorio(0.12f, 0.17f), aleatorio(0.08f, 0.12f), aleatorio(0.12f, 0.17f));
                c.pos = Vec3(x + aleatorio(-0.05f, 0.05f), 2 * b.mitad.y + c.mitad.y + 0.002f, z + aleatorio(-0.05f, 0.05f));
                c.soporte = base;
                f.agregar(c);
            }
        }
    // tablones de falso techo encima del montón
    CuerpoRigido t;
    t.tipo = T_PLANCHA; t.mitad = Vec3(0.30f, 0.015f, 0.30f); t.masa = 4; t.color = Vec3(0.92f, 0.92f, 0.88f);
    t.pos = Vec3(p.x + aleatorio(-0.3f, 0.3f), 0.8f, p.z + aleatorio(-0.3f, 0.3f));
    t.dormido = false; t.apoyado = false; t.mu = 0.6f;
    f.agregar(t);
    polvoEn(Vec3(p.x, 0.6f, p.z), 90, std::max(ancho, largo) * 0.5f);
    sonidos.push_back({S_DERRUMBE, 0.8f, Vec3(p.x, 1.0f, p.z)});
}

// Viga caída en el vano de la salida libre, apoyada sobre dos trozos de muro:
// deja un hueco de ~1 m de alto → solo se pasa agachado [C].
void Escenario::crearViga(MundoFisico& f, int salida) {
    auto pieza = [&](int tipo, Vec3 c, Vec3 m, float masa, Vec3 col) {
        CuerpoRigido b;
        b.tipo = tipo; b.pos = c; b.mitad = m; b.masa = masa; b.mu = 0.9f; b.rest = 0.02f;
        b.color = col; b.dormido = true; b.apoyado = true; b.soporte = -1;
        return f.agregar(b);
    };
    Vec3 centro;
    int a;
    if (salida == 0) {          // puerta A (vano a lo largo de x, en z = SZ0)
        centro = Vec3(2.0f, 0, SZ0 + 1.05f);       // antes del vano: encima de ella no se cabe bajo el dintel
        a = pieza(T_ESCOMBRO, centro + Vec3(-0.64f, 0.12f, 0), Vec3(0.18f, 0.12f, 0.2f), 120, COLOR_CONCRETO * 0.92f);
        pieza(T_ESCOMBRO, centro + Vec3(0.64f, 0.12f, 0), Vec3(0.18f, 0.12f, 0.2f), 120, COLOR_CONCRETO * 1.04f);
        int v = pieza(T_VIGA, centro + Vec3(0, 0.372f, 0), Vec3(1.0f, 0.13f, 0.17f), 300, COLOR_CONCRETO);
        f.cuerpos[v].soporte = a;
    } else {                    // puerta B (vano a lo largo de z, en x = SX1)
        centro = Vec3(SX1 - 1.05f, 0, 28.2f);
        a = pieza(T_ESCOMBRO, centro + Vec3(0, 0.12f, -0.64f), Vec3(0.2f, 0.12f, 0.18f), 120, COLOR_CONCRETO * 0.92f);
        pieza(T_ESCOMBRO, centro + Vec3(0, 0.12f, 0.64f), Vec3(0.2f, 0.12f, 0.18f), 120, COLOR_CONCRETO * 1.04f);
        int v = pieza(T_VIGA, centro + Vec3(0, 0.372f, 0), Vec3(0.17f, 0.13f, 1.0f), 300, COLOR_CONCRETO);
        f.cuerpos[v].soporte = a;
    }
    polvoEn(centro + Vec3(0, 1.2f, 0), 110, 0.9f);
    sonidos.push_back({S_DERRUMBE, 1.0f, centro + Vec3(0, 1.2f, 0)});
}

// El polvo y el crujido avisan ~1 s antes de que caiga el escombro
void Escenario::anunciarEscombro(const Vec3& p, int tipo, float demora) {
    avisos.push_back({p, demora, tipo});
    sonidos.push_back({S_CRUJIDO, 0.7f, Vec3(p.x, altura, p.z)});
}

void Escenario::iniciarReplica() {
    escombrosCreados = 0;
    tProximoEscombro = 0.8f;
    tProximoDirigido = 1.2f;
}

float Escenario::factorPiso(const Vec3& p) const {
    for (const auto& v : vidrios) if (v.contieneXZ(p)) return 0.55f;
    return 1.0f;
}

// Eventos del sismo: corte de energía, luminarias, ventanas, escombros y partículas
void Escenario::actualizar(float dt, float tSismo, bool sismoActivo, float intens, float aG, float pga,
                           MundoFisico& f, const Vec3& posJug, bool jugadorProtegido) {
    colisionPuertas(f);
    if (sismoActivo) {
        if (!corteEnergia && tSismo > 6.0f) { corteEnergia = true; }
        // parpadeo de luminarias antes del corte
        for (auto& l : lamparas) {
            if (l.caida) { l.encendida = false; continue; }
            if (corteEnergia) { l.encendida = false; continue; }
            l.parpadeo -= dt;
            if (intens > 0.25f && l.parpadeo <= 0) {
                l.encendida = aleatorio(0, 1) > 0.35f * intens;
                l.parpadeo = aleatorio(0.04f, 0.3f);
            }
            // luminarias frágiles: se desprenden si la oscilación es grande
            if (l.fragil && std::sqrt(l.ux * l.ux + l.uz * l.uz) > 0.16f) {
                l.caida = true; l.encendida = false;
                CuerpoRigido b;
                b.tipo = T_LAMPARA; b.modelo = modeloLampara;
                b.mitad = Vec3(0.30f, 0.075f, 0.30f);
                b.pos = l.anclaje + Vec3(l.ux, -l.L - 0.08f, l.uz);
                b.vel = Vec3(l.vx, 0, l.vz);
                b.masa = 6; b.mu = 0.4f; b.rest = 0.2f; b.dormido = false; b.apoyado = false;
                b.color = Vec3(0.8f, 0.8f, 0.8f);
                f.agregar(b);
                sonidos.push_back({S_LAMPARA, 0.8f, b.pos});
            }
        }
        if (corteEnergia) for (auto& l : lamparas) l.encendida = false;
        // ventanas que se rompen cuando la aceleración real supera ~0.22 g
        for (auto& v : ventanas) {
            if (v.rota || aG < 0.22f) continue;
            if (aleatorio(0, 1) < dt * 2.5f * (aG - 0.22f)) {
                v.rota = true;
                sonidos.push_back({S_VIDRIO, 1.0f, v.centro});
                if (dif.vidriosEnPiso) {                     // vidrios en el piso, del lado interior
                    float a = v.ancho / 2 + 0.15f;
                    Vec3 cen = edificio.centro();
                    if (v.paraleloX) {
                        bool norte = v.centro.z > cen.z;
                        float z0 = norte ? v.centro.z - 1.1f : v.centro.z + 0.1f, z1 = norte ? v.centro.z - 0.1f : v.centro.z + 1.1f;
                        vidrios.push_back(AABB(Vec3(v.centro.x - a, 0, z0), Vec3(v.centro.x + a, 0.02f, z1)));
                    } else {
                        bool este = v.centro.x > cen.x;
                        float x0 = este ? v.centro.x - 1.1f : v.centro.x + 0.1f, x1 = este ? v.centro.x - 0.1f : v.centro.x + 1.1f;
                        vidrios.push_back(AABB(Vec3(x0, 0, v.centro.z - a), Vec3(x1, 0.02f, v.centro.z + a)));
                    }
                }
                for (int i = 0; i < 70; ++i) {
                    Particula q;
                    q.p = v.centro + (v.paraleloX ? Vec3(aleatorio(-v.ancho / 2, v.ancho / 2), aleatorio(-0.6f, 0.6f), 0)
                                                  : Vec3(0, aleatorio(-0.6f, 0.6f), aleatorio(-v.ancho / 2, v.ancho / 2)));
                    q.v = Vec3(aleatorio(-1.5f, 1.5f), aleatorio(0, 1.5f), aleatorio(-1.5f, 1.5f));
                    q.vida = q.vidaMax = aleatorio(1.0f, 2.5f); q.tam = 3; q.color = Vec3(0.75f, 0.88f, 0.95f); q.tipo = 2;
                    particulas.push_back(q);
                }
            }
        }
        // caída de plancha del cielo raso sobre quien no se protegió
        if (!panelSobreJugador && tSismo > 7.0f) {
            panelSobreJugador = true;
            if (!jugadorProtegido && dentroEdificio(posJug)) soltarEscombro(f, posJug + Vec3(0.15f, 0, 0.1f), T_PLANCHA);
        }
        // colapso que bloquea una ruta
        if (!bloqueoCreado && tSismo > 8.5f) { bloqueoCreado = true; crearBloqueo(f); }
        // montones de escombros en las rutas (uno cada ~1,3 s desde los 9,5 s)
        for (size_t i = 0; i < montonesPos.size(); ++i) {
            if (montonesPos[i].y > 0.5f) continue;            // ya creado (marca en y)
            if (tSismo < 9.5f + 1.3f * i) continue;
            const Vec3 m = montonesPos[i];
            crearMonton(f, m, 1.3f, 0.9f);
            montonesPos[i].y = 1.0f;
        }
        if (dif.vigaSalidaB && !vigaCreada && tSismo > 11.0f) { vigaCreada = true; crearViga(f, 1 - bloqueo); }
        if (dif.cableElectrico && !cableActivo && tSismo > 7.5f) {
            cableActivo = true;
            sonidos.push_back({S_CHISPA, 1.0f, cablePos + Vec3(0, 0.3f, 0)});
        }
        // escombros dirigidos: caen cerca de quien está fuera de una zona segura
        if (dif.cadenciaDirigidos > 0 && intens > 0.3f && tSismo > tProximoDirigido &&
            dentroEdificio(posJug) && !jugadorProtegido) {
            tProximoDirigido = tSismo + dif.cadenciaDirigidos * aleatorio(0.7f, 1.3f);
            float ang = aleatorio(0, 2 * PI_F), r = aleatorio(0, 1) < 0.3f ? 0.0f : aleatorio(0.5f, 1.3f);
            Vec3 p = posJug + Vec3(std::cos(ang) * r, 0, std::sin(ang) * r);
            bool enZona = false;
            for (const auto& z : zonas) if (z.area.inflado(0.5f).contieneXZ(p)) enZona = true;
            if (!enZona && dentroEdificio(p)) anunciarEscombro(p, aleatorio(0, 1) < 0.55f ? T_PLANCHA : T_ESCOMBRO, aleatorio(0.8f, 1.1f));
        }
        // escombros aleatorios (nunca sobre zonas seguras)
        if (tSismo > tProximoEscombro && escombrosCreados < (int)(16.0f * pga * dif.factorEscombros + 0.5f) && intens > 0.3f) {
            tProximoEscombro = tSismo + aleatorio(0.6f, 1.6f) / std::max(0.8f, dif.factorEscombros * 0.6f);
            const AABB& s = zonasEscombro[aleatorio(0, 1) < 0.75f ? 0 : aleatorioEntero(0, (int)zonasEscombro.size() - 1)];
            Vec3 p(aleatorio(s.min.x, s.max.x), 0, aleatorio(s.min.z, s.max.z));
            bool enZona = false;
            for (const auto& z : zonas) if (z.area.inflado(0.7f).contieneXZ(p)) enZona = true;
            if (!enZona) { soltarEscombro(f, p, aleatorio(0, 1) < 0.5f ? T_PLANCHA : T_ESCOMBRO); ++escombrosCreados; }
        }
        // tejas que se desprenden del alero: caen junto a los muros (radio de la fachada)
        if (tSismo > tProximaTeja && intens > 0.3f) {
            tProximaTeja = tSismo + aleatorio(0.25f, 0.9f) / std::max(0.6f, dif.factorEscombros);
            int lado = aleatorioEntero(0, 3);
            Vec3 p, v;
            if (lado < 2) { float s = lado ? 1.0f : -1.0f; p = Vec3(s * (xAlero - 0.1f), yAlero + 0.05f, aleatorio(zAlero0, zAlero1)); v = Vec3(s * aleatorio(0.6f, 1.8f), 0.3f, 0); }
            else { float zz = lado == 2 ? zAlero0 : zAlero1; float xx = aleatorio(-xAlero, xAlero);
                   p = Vec3(xx, yAlero + (yCumbrera - yAlero) * (1 - std::fabs(xx) / xAlero) + 0.05f, zz + (lado == 2 ? 0.1f : -0.1f));
                   v = Vec3(0, 0.3f, (lado == 2 ? -1.0f : 1.0f) * aleatorio(0.6f, 1.6f)); }
            soltarTeja(f, p, v);
        }
        // y sobre quien esté bajo el alero (a menos de 1,5 m de un muro, por fuera)
        if (!dentroEdificio(posJug) && intens > 0.3f && aleatorio(0, 1) < dt * 0.8f * intens) {
            float dx = std::max(std::max(edificio.min.x - posJug.x, 0.0f), posJug.x - edificio.max.x);
            float dz = std::max(std::max(edificio.min.z - posJug.z, 0.0f), posJug.z - edificio.max.z);
            if (std::sqrt(dx * dx + dz * dz) < 1.5f) {
                soltarTeja(f, Vec3(posJug.x + aleatorio(-0.3f, 0.3f), yAlero, posJug.z + aleatorio(-0.3f, 0.3f)), Vec3(0, 0, 0));
                sonidos.push_back({S_CRUJIDO, 0.5f, Vec3(posJug.x, yAlero, posJug.z)});
            }
        }
        // alarmas de los autos y ramas de los árboles (los postes se actualizan aparte)
        for (auto& a : autos)
            if (!a.alarma && intens > 0.35f && aleatorio(0, 1) < dt * 0.5f) { a.alarma = true; sonidos.push_back({S_ALARMA_AUTO, 1.0f, a.pos}); }
        if (intens > 0.4f && aleatorio(0, 1) < dt * 0.6f * intens * dif.factorEscombros) {
            int k = aleatorioEntero(0, (int)peligros.size() - 1);
            if (peligros[k].tipo == PE_ARBOL) {
                float ang = aleatorio(0, 2 * PI_F), rr = aleatorio(0.5f, 2.5f);
                CuerpoRigido b;
                b.tipo = T_ESCOMBRO;
                b.mitad = aleatorio(0, 1) < 0.5f ? Vec3(aleatorio(0.4f, 0.8f), 0.05f, 0.05f) : Vec3(0.05f, 0.05f, aleatorio(0.4f, 0.8f));
                b.pos = peligros[k].c + Vec3(std::cos(ang) * rr, aleatorio(3.0f, 4.0f), std::sin(ang) * rr);
                b.masa = 6; b.mu = 0.6f; b.rest = 0.1f; b.color = Vec3(0.35f, 0.24f, 0.14f); b.dormido = false; b.apoyado = false;
                f.agregar(b);
                sonidos.push_back({S_CRUJIDO, 0.6f, b.pos});
            }
        }
        // hojas que se desprenden de los árboles de otoño con el movimiento
        for (const auto& a : arbolesOtono) {
            int nh = (int)(intens * 14.0f * dt + aleatorio(0, 1));
            for (int i = 0; i < nh && particulas.size() < 4000; ++i) {
                Particula q;
                float ang = aleatorio(0, 2 * PI_F), rr = aleatorio(0.3f, 3.0f);
                q.p = a.pos + Vec3(std::cos(ang) * rr, aleatorio(2.0f, 5.0f), std::sin(ang) * rr);
                q.v = Vec3(aleatorio(-0.3f, 0.3f), aleatorio(-0.6f, -0.3f), aleatorio(-0.3f, 0.3f));
                q.vida = q.vidaMax = aleatorio(6.0f, 10.0f); q.tam = 5;
                q.color = aleatorio(0, 1) < 0.5f ? Vec3(0.85f, 0.35f, 0.08f) : Vec3(0.75f, 0.18f, 0.06f);
                q.tipo = 4;
                particulas.push_back(q);
            }
        }
        // polvo que cae del techo
        int n = (int)(intens * 90.0f * dt + aleatorio(0, 1));
        for (int i = 0; i < n && particulas.size() < 4000; ++i) {
            Particula q;
            q.p = Vec3(posJug.x + aleatorio(-7, 7), altura - 0.05f, posJug.z + aleatorio(-7, 7));
            if (!dentroEdificio(q.p)) continue;
            q.v = Vec3(aleatorio(-0.1f, 0.1f), aleatorio(-0.9f, -0.3f), aleatorio(-0.1f, 0.1f));
            q.vida = q.vidaMax = aleatorio(2.5f, 4.5f); q.tam = 2.5f; q.color = Vec3(0.72f, 0.68f, 0.6f); q.tipo = 0;
            particulas.push_back(q);
        }
    }
    // avisos de caída: un hilo de polvo cae del techo y luego el escombro
    for (auto& a : avisos) {
        a.t -= dt;
        for (int i = 0; i < 3 && particulas.size() < 4000; ++i) {
            Particula q;
            q.p = Vec3(a.pos.x + aleatorio(-0.18f, 0.18f), altura - 0.03f, a.pos.z + aleatorio(-0.18f, 0.18f));
            q.v = Vec3(0, aleatorio(-2.2f, -1.2f), 0);
            q.vida = q.vidaMax = 1.4f; q.tam = 3; q.color = Vec3(0.78f, 0.74f, 0.66f); q.tipo = 0;
            particulas.push_back(q);
        }
        if (a.t <= 0) soltarEscombro(f, a.pos, a.tipo);
    }
    avisos.erase(std::remove_if(avisos.begin(), avisos.end(), [](const Aviso& a) { return a.t <= 0; }), avisos.end());
    // chispas del cable eléctrico
    if (cableActivo) {
        tChispa -= dt;
        if (tChispa <= 0) {
            tChispa = aleatorio(0.15f, 0.9f);
            int n = aleatorioEntero(8, 22);
            Vec3 punta = cablePos + Vec3(0.25f, 0.05f, 0.1f);
            for (int i = 0; i < n && particulas.size() < 4000; ++i) {
                Particula q;
                q.p = punta;
                q.v = Vec3(aleatorio(-1.6f, 1.6f), aleatorio(0.8f, 2.8f), aleatorio(-1.6f, 1.6f));
                q.vida = q.vidaMax = aleatorio(0.25f, 0.7f); q.tam = 3; q.color = Vec3(1.0f, 0.85f, 0.35f); q.tipo = 3;
                particulas.push_back(q);
            }
            if (aleatorio(0, 1) < 0.5f) sonidos.push_back({S_CHISPA, aleatorio(0.4f, 0.9f), punta});
        }
    }
    // integración de partículas
    for (auto& q : particulas) {
        if (q.tipo == 4) {                   // hoja: cae despacio balanceándose hasta posarse
            if (q.p.y > 0.02f) {
                q.p += (q.v + Vec3(std::sin(q.vida * 2.3f) * 0.6f, 0, std::cos(q.vida * 1.7f) * 0.6f)) * dt;
                if (q.p.y < 0.02f) q.p.y = 0.02f;
            }
        } else if (q.tipo == 3) {            // chispa: balística, se apaga al tocar el piso
            q.v.y -= 9.8f * dt;
            q.p += q.v * dt;
            if (q.p.y < 0.01f) { q.p.y = 0.01f; q.v = q.v * 0.3f; q.v.y = -q.v.y; q.vida *= 0.5f; }
        } else if (q.tipo == 2) {            // vidrio: caída balística con rebote
            q.v.y -= 9.8f * dt;
            q.p += q.v * dt;
            if (q.p.y < 0.01f) { q.p.y = 0.01f; q.v = q.v * 0.25f; q.v.y = -q.v.y; }
        } else if (q.tipo == 1) {            // nube de polvo
            q.v = q.v * std::exp(-1.5f * dt);
            q.v.y += 0.05f * dt;
            q.p += q.v * dt;
        } else {
            q.p += q.v * dt;
            if (q.p.y < 0.02f) q.vida = 0;
        }
        q.vida -= dt;
    }
    particulas.erase(std::remove_if(particulas.begin(), particulas.end(),
                                    [](const Particula& q) { return q.vida <= 0; }), particulas.end());
}

// Eventos del motor físico → sonidos, polvo y libros que caen de los estantes
void Escenario::procesarEventos(MundoFisico& f) {
    std::vector<EventoFisico> ev;
    ev.swap(f.eventos);
    for (const auto& e : ev) {
        if (e.tipo == EF_IMPACTO) {
            if (e.magnitud > 35) { sonidos.push_back({S_IMPACTO_FUERTE, limitar(e.magnitud / 120.0f, 0.3f, 1.0f), e.pos}); polvoEn(e.pos, 25, 0.4f); }
            else if (e.magnitud > 4) sonidos.push_back({S_IMPACTO, limitar(e.magnitud / 35.0f, 0.1f, 1.0f), e.pos});
        } else if (e.tipo == EF_VUELCO) {
            sonidos.push_back({S_IMPACTO_FUERTE, 1.0f, e.pos});
            polvoEn(e.pos, 60, 0.8f);
        } else if (e.tipo == EF_SUELTA_OBJETOS && e.cuerpo >= 0 && e.cuerpo < (int)f.cuerpos.size()) {
            CuerpoRigido s = f.cuerpos[e.cuerpo];    // copia (agregar() puede reubicar el vector)
            Vec3 dir = (s.ejeVuelco == 1) ? Vec3(s.signoVuelco, 0, 0) : Vec3(0, 0, s.signoVuelco);
            float ancho = (s.ejeVuelco == 1) ? s.mitadOriginal.z : s.mitadOriginal.x;
            float prof = (s.ejeVuelco == 1) ? s.mitadOriginal.x : s.mitadOriginal.z;
            const Vec3 colores[] = {Vec3(0.68f, 0.14f, 0.12f), Vec3(0.15f, 0.3f, 0.62f), Vec3(0.16f, 0.5f, 0.24f), Vec3(0.85f, 0.7f, 0.18f)};
            for (int k = 0; k < 6; ++k) {
                CuerpoRigido b;
                b.tipo = T_LIBRO;
                b.mitad = Vec3(aleatorio(0.08f, 0.11f), aleatorio(0.025f, 0.04f), aleatorio(0.10f, 0.13f));
                Vec3 lateral = (s.ejeVuelco == 1) ? Vec3(0, 0, 1) : Vec3(1, 0, 0);
                b.pos = Vec3(s.pos.x, s.pos.y - s.mitadOriginal.y + aleatorio(0.6f, 1.8f), s.pos.z) +
                        dir * (prof + 0.15f) + lateral * aleatorio(-ancho * 0.8f, ancho * 0.8f);
                b.vel = dir * aleatorio(0.8f, 2.2f) + Vec3(0, aleatorio(0, 0.8f), 0);
                b.masa = 1.0f; b.mu = 0.4f; b.rest = 0.3f; b.dormido = false; b.apoyado = false;
                b.color = colores[k % 4];
                f.agregar(b);
            }
        }
    }
}

std::vector<Luz> Escenario::luces(const Vec3& cam, float tiempo) const {
    std::vector<Luz> v;
    if (!corteEnergia) {
        for (const auto& l : lamparas)
            if (l.encendida && !l.caida)
                v.push_back({l.anclaje + Vec3(l.ux, -l.L - 0.05f, l.uz), Vec3(1.0f, 0.93f, 0.80f) * 1.1f});
    } else {
        for (const auto& e : lucesEmergencia) {
            float pulso = 0.85f + 0.15f * std::sin(tiempo * 3.0f);
            v.push_back({e.pos, e.color * pulso});
        }
    }
    // se envían al shader las más cercanas a la cámara (descarte de luces)
    std::sort(v.begin(), v.end(), [&](const Luz& a, const Luz& b) {
        return longitud(a.pos - cam) < longitud(b.pos - cam);
    });
    if ((int)v.size() > Renderizador::MAX_LUCES) v.resize(Renderizador::MAX_LUCES);
    return v;
}

// ---------------------------------------------------------------------
//  Dibujo
// ---------------------------------------------------------------------
void Escenario::dibujarCartel(Renderizador& r, const Vec3& c, int dir, float ancho, float alto, const Vec3& color) {
    Vec3 m = (dir <= 1) ? Vec3(0.025f, alto / 2, ancho / 2) : Vec3(ancho / 2, alto / 2, 0.025f);
    r.emisivo(0.85f);
    r.dibujarCaja(AABB::desdeCentro(c, m), color);
    r.emisivo(0);
}

void Escenario::dibujarCuerpo(Renderizador& r, const CuerpoRigido& b) {
    if (!b.activo) return;
    Vec3 centro = b.pos, escala = b.mitad;
    float ang = 0;
    if (b.ejeVuelco != 0 && (b.theta > 0 || b.volcado)) {
        escala = b.mitadOriginal;
        ang = b.theta * 180.0f / PI_F;
        if (!b.volcado) {   // centro rotado alrededor de la arista de giro
            Vec3 c0 = b.pos - b.pivote;
            float phi = (b.ejeVuelco == 1) ? -b.signoVuelco * b.theta : b.signoVuelco * b.theta;
            float cs = std::cos(phi), sn = std::sin(phi);
            if (b.ejeVuelco == 1) centro = b.pivote + Vec3(c0.x * cs - c0.y * sn, c0.x * sn + c0.y * cs, c0.z);
            else                  centro = b.pivote + Vec3(c0.x, c0.y * cs - c0.z * sn, c0.y * sn + c0.z * cs);
        }
    }
    glPushMatrix();
    glTranslatef(centro.x, centro.y, centro.z);
    if (ang != 0) {
        if (b.ejeVuelco == 1) glRotatef(-b.signoVuelco * ang, 0, 0, 1);
        else                  glRotatef(b.signoVuelco * ang, 1, 0, 0);
    }
    glScalef(escala.x, escala.y, escala.z);
    glRotatef(b.yaw, 0, 1, 0);
    if (b.modelo >= 0) {
        r.dibujarModelo(b.modelo);
    } else {
        if (b.tipo == T_ESCOMBRO || b.tipo == T_VIGA) r.patron(P_CONCRETO);
        glColor3f(b.color.x, b.color.y, b.color.z);
        r.dibujarCubo();
        r.patron(P_NINGUNO);
    }
    glPopMatrix();
}

void Escenario::dibujarOpacos(Renderizador& r, const MundoFisico& f, bool conTecho) {
    r.brillo(0.05f); r.patron(P_CESPED);  r.dibujarMalla(loteExterior);
    r.patron(P_NINGUNO);
    if (modeloParque >= 0) { r.brillo(0.04f); r.dibujarModelo(modeloParque); }
    // postes de luz (fuste, brazo y luminaria), girando sobre la base al caer
    {

        r.brillo(0.4f);
        for (const auto& p : postes) {
            if (p.caido) continue;                  // caído es un cuerpo rígido (se dibuja aparte)
            glPushMatrix();
            glTranslatef(p.base.x, 0, p.base.z);
            if (p.theta > 0) {
                Vec3 eje = cruz(Vec3(0, 1, 0), p.dir);
                glRotatef(p.theta * 180.0f / PI_F, eje.x, eje.y, eje.z);
            }
            glColor3f(0.42f, 0.43f, 0.45f);
            glPushMatrix(); glRotatef(-90, 1, 0, 0); geoCilindro(0.11f, 0.07f, p.altura, 10); glPopMatrix();
            r.contar(20);
            r.dibujarCaja(AABB(Vec3(-0.04f, p.altura - 0.1f, -0.04f), Vec3(0.9f, p.altura - 0.02f, 0.04f)), Vec3(0.42f, 0.43f, 0.45f));
            r.emisivo(corteEnergia ? 0.0f : 0.6f);
            r.dibujarCaja(AABB(Vec3(0.7f, p.altura - 0.2f, -0.12f), Vec3(1.1f, p.altura - 0.08f, 0.12f)), Vec3(0.95f, 0.92f, 0.8f));
            r.emisivo(0);
            glPopMatrix();
        }
        r.brillo(0.25f);
    }
    // autos estacionados
    if (modeloAuto >= 0) {
        const Vec3 h = r.malla(modeloAuto).mitadOriginal;
        r.brillo(0.6f);
        for (const auto& a : autos) {
            // destruido: aplastado (más bajo, algo ensanchado y ladeado) y sin brillo
            const float k = a.destruido ? 0.66f : 1.0f;
            glPushMatrix();
            glTranslatef(a.pos.x, h.y * k, a.pos.z);
            glRotatef(a.yaw, 0, 1, 0);
            if (a.destruido) { glRotatef(4.0f, 0, 0, 1); glRotatef(-2.5f, 1, 0, 0); r.brillo(0.05f); }
            glScalef(h.x * (a.destruido ? 1.04f : 1.0f), h.y * k, h.z);
            r.dibujarModelo(modeloAuto);
            glPopMatrix();
            if (a.destruido) r.brillo(0.6f);
        }
        // vidrios estallados del auto destruido (parabrisas, luneta y ventanas laterales),
        // en las coordenadas del modelo (m; frente hacia +z) con el mismo aplastamiento
        if (!r.enPasadaSombra())
            for (const auto& a : autos) {
                if (!a.destruido) continue;
                const float k = 0.66f;
                glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDisable(GL_CULL_FACE);
                r.patron(P_VIDRIO_ROTO); r.alfa(0.45f); r.brillo(0.9f);
                auto panel = [&](const Vec3& c, float rx, float rz, const Vec3& mitad) {
                    glPushMatrix();
                    glTranslatef(c.x, c.y, c.z);
                    if (rx != 0) glRotatef(rx, 1, 0, 0);
                    if (rz != 0) glRotatef(rz, 0, 0, 1);
                    r.dibujarCaja(AABB::desdeCentro(Vec3(), mitad), Vec3(0.55f, 0.62f, 0.66f));
                    glPopMatrix();
                };
                glPushMatrix();
                glTranslatef(a.pos.x, h.y * k, a.pos.z);
                glRotatef(a.yaw, 0, 1, 0);
                glRotatef(4.0f, 0, 0, 1); glRotatef(-2.5f, 1, 0, 0);
                glScalef(1.04f, k, 1.0f);
                glTranslatef(0, -h.y, 0);
                panel(Vec3(0, 1.25f, 0.76f), 27.9f, 0, Vec3(0.62f, 0.012f, 0.41f));     // parabrisas
                panel(Vec3(0, 1.25f, -1.10f), -24.2f, 0, Vec3(0.60f, 0.012f, 0.45f));   // luneta
                panel(Vec3(0.69f, 1.19f, -0.15f), 0, 23.8f, Vec3(0.012f, 0.18f, 1.0f));  // laterales
                panel(Vec3(-0.69f, 1.19f, -0.15f), 0, -23.8f, Vec3(0.012f, 0.18f, 1.0f));
                glPopMatrix();
                r.patron(P_NINGUNO); r.alfa(1.0f); r.brillo(0.6f);
                glEnable(GL_CULL_FACE); glDisable(GL_BLEND);
            }
        r.brillo(0.25f);
    }
    // pinos del parque (follaje de tarjetas de dos caras)
    if (modeloPino >= 0) {
        const Vec3 h = r.malla(modeloPino).mitadOriginal;
        glDisable(GL_CULL_FACE);
        for (const auto& p : pinos) {
            glPushMatrix();
            glTranslatef(p.pos.x, h.y * p.escala + (terreno.vacio() ? 0.0f : terreno.altura(p.pos.x, p.pos.z)), p.pos.z);
            glRotatef(p.yaw, 0, 1, 0);
            glScalef(h.x * p.escala, h.y * p.escala, h.z * p.escala);
            r.dibujarModelo(modeloPino);
            glPopMatrix();
        }
        if (!r.enPasadaSombra()) glEnable(GL_CULL_FACE);
    }
    // árboles de otoño: las hojas son tarjetas de dos caras (sin descarte de caras)
    if (modeloArbol >= 0) {
        const Vec3 h = r.malla(modeloArbol).mitadOriginal;
        glDisable(GL_CULL_FACE);
        for (const auto& a : arbolesOtono) {
            glPushMatrix();
            glTranslatef(a.pos.x, h.y, a.pos.z);
            glRotatef(a.yaw, 0, 1, 0);
            glScalef(h.x, h.y, h.z);
            r.dibujarModelo(modeloArbol);
            glPopMatrix();
        }
        if (!r.enPasadaSombra()) glEnable(GL_CULL_FACE);
    }
    r.patron(P_CONCRETO); r.dibujarMalla(loteCerco);
    r.brillo(0.35f); r.patron(P_BALDOSA); r.dibujarMalla(lotePiso);
    r.brillo(0.08f); r.patron(P_MURO);    r.dibujarMalla(loteMuros);
    r.patron(P_NINGUNO); r.dibujarMalla(loteDecor);
    if (conTecho) {
        r.dibujarMalla(loteTecho);
        glDisable(GL_CULL_FACE);                     // los aleros se ven desde abajo
        r.brillo(0.15f);
        r.dibujarMalla(loteBajoTejado);
        r.dibujarMalla(loteCumbrera);
        r.patron(P_TEJAS);
        r.dibujarMalla(loteTejado);
        r.patron(P_NINGUNO);
        if (!r.enPasadaSombra()) glEnable(GL_CULL_FACE);
        r.brillo(0.08f);
    }
    // puertas de salida (hojas de madera con barra antipánico)
    for (const auto& p : puertas) {
        Vec3 d = p.cerrada * std::cos(p.theta) + p.afuera * std::sin(p.theta);
        float ang = std::atan2(-d.z, d.x) * 180.0f / PI_F;
        glPushMatrix();
        glTranslatef(p.bisagra.x, 0, p.bisagra.z);
        glRotatef(ang, 0, 1, 0);
        r.dibujarCaja(AABB(Vec3(0.02f, 0.01f, -0.025f), Vec3(p.ancho - 0.01f, 2.17f, 0.025f)), Vec3(0.52f, 0.33f, 0.18f));
        r.dibujarCaja(AABB(Vec3(0.12f, 1.0f, -0.06f), Vec3(p.ancho - 0.1f, 1.06f, 0.06f)), Vec3(0.75f, 0.75f, 0.78f));
        r.dibujarCaja(AABB(Vec3(0.18f, 1.4f, -0.028f), Vec3(p.ancho - 0.18f, 1.95f, 0.028f)), Vec3(0.55f, 0.7f, 0.78f));
        glPopMatrix();
    }

    // marcas de zonas seguras y punto de reunión
    r.patron(P_FRANJAS); r.emisivo(0.25f);
    for (const auto& z : zonas)
        r.dibujarCaja(AABB(Vec3(z.area.min.x, 0.0f, z.area.min.z), Vec3(z.area.max.x, 0.011f, z.area.max.z)), VERDE_SEGURIDAD);
    r.dibujarCaja(AABB(Vec3(puntoReunion.min.x, -0.01f, puntoReunion.min.z), Vec3(puntoReunion.max.x, 0.012f, puntoReunion.max.z)),
                  Vec3(0.1f, 0.65f, 0.3f));
    r.patron(P_NINGUNO);

    // vidrios rotos en el piso (trozos pequeños y brillantes)
    r.brillo(1.5f);
    for (size_t k = 0; k < vidrios.size(); ++k) {
        const AABB& v = vidrios[k];
        unsigned h = 2166136261u ^ (unsigned)(k * 16777619u);
        for (int i = 0; i < 34; ++i) {
            h = h * 1664525u + 1013904223u; float u = (h >> 8) / 16777216.0f;
            h = h * 1664525u + 1013904223u; float w = (h >> 8) / 16777216.0f;
            h = h * 1664525u + 1013904223u; float s = 0.025f + 0.05f * ((h >> 8) / 16777216.0f);
            Vec3 c(v.min.x + u * (v.max.x - v.min.x), 0.006f, v.min.z + w * (v.max.z - v.min.z));
            r.dibujarCaja(AABB::desdeCentro(c, Vec3(s, 0.004f, s * 0.6f)), Vec3(0.72f, 0.86f, 0.92f));
        }
    }
    r.brillo(0.25f);

    // flechas fotoluminiscentes de ruta
    r.emisivo(0.6f);
    glColor3f(0.15f, 0.85f, 0.35f);
    glNormal3f(0, 1, 0);
    for (const auto& fl : flechas) {
        glPushMatrix();
        glTranslatef(fl.pos.x, fl.pos.y, fl.pos.z);
        glRotatef(-fl.angulo, 0, 1, 0);
        glBegin(GL_TRIANGLES);
        glVertex3f(0.45f, 0, 0); glVertex3f(0.05f, 0, -0.3f); glVertex3f(0.05f, 0, 0.3f);
        glVertex3f(0.05f, 0, -0.11f); glVertex3f(-0.4f, 0, -0.11f); glVertex3f(-0.4f, 0, 0.11f);
        glVertex3f(0.05f, 0, -0.11f); glVertex3f(-0.4f, 0, 0.11f); glVertex3f(0.05f, 0, 0.11f);
        glEnd();
        glPopMatrix();
        r.contar(3);
    }
    r.emisivo(0);

    // carteles de salida (sobre cada puerta) y de zona segura
    for (const auto& s : salidas) dibujarCartel(r, s.cartel, s.dirCartel, 0.9f, 0.32f, VERDE_SEGURIDAD);
    for (const auto& z : zonas) dibujarCartel(r, z.cartel, z.dirCartel, 0.42f, 0.42f, VERDE_SEGURIDAD);
    // poste del punto de reunión (esquina NE del área)
    const Vec3 poste(puntoReunion.max.x - 0.1f, 0, puntoReunion.max.z - 0.1f);
    r.dibujarCaja(AABB(poste + Vec3(-0.05f, 0, -0.05f), poste + Vec3(0.05f, 2.2f, 0.05f)), Vec3(0.5f, 0.5f, 0.5f));
    dibujarCartel(r, poste + Vec3(0, 2.35f, 0.08f), 2, 1.3f, 0.5f, VERDE_SEGURIDAD);
    dibujarCartel(r, poste + Vec3(0.08f, 2.35f, 0), 0, 1.3f, 0.5f, VERDE_SEGURIDAD);
    // pizarra del classroom (fija al muro oeste)
    if (modeloPizarra >= 0) {
        glPushMatrix();
        glTranslatef(pizarraCentro.x, pizarraCentro.y, pizarraCentro.z);
        glScalef(pizarraMitad.x, pizarraMitad.y, pizarraMitad.z);
        r.dibujarModelo(modeloPizarra);
        glPopMatrix();
    }

    // luminarias
    // luminarias colgantes del classroom: el modelo incluye el cable, se rota
    // alrededor del anclaje según la oscilación del péndulo
    for (const auto& l : lamparas) {
        if (l.caida) continue;
        r.emisivo(l.encendida && !corteEnergia ? 0.9f : 0.0f);
        glPushMatrix();
        glTranslatef(l.anclaje.x, l.anclaje.y, l.anclaje.z);
        glRotatef(std::atan2(l.uz, l.L) * 180.0f / PI_F, 1, 0, 0);
        glRotatef(-std::atan2(l.ux, l.L) * 180.0f / PI_F, 0, 0, 1);
        if (modeloLampara >= 0) {
            const Malla& m = r.malla(modeloLampara);
            float s = l.L / std::max(0.1f, 2.0f * m.mitadOriginal.y - 0.15f);
            glTranslatef(0, -m.mitadOriginal.y * s, 0);
            glScalef(m.mitadOriginal.x * s, m.mitadOriginal.y * s, m.mitadOriginal.z * s);
            r.dibujarModelo(modeloLampara);
        } else { glTranslatef(0, -l.L, 0); glScalef(0.13f, 0.13f, 0.13f); glColor3f(0.9f, 0.9f, 0.9f); r.dibujarCubo(); }
        glPopMatrix();
    }
    r.emisivo(0);
    // luces de emergencia (cajitas)
    if (corteEnergia) r.emisivo(1.2f);
    for (const auto& e : lucesEmergencia)
        r.dibujarCaja(AABB::desdeCentro(e.pos + Vec3(0, 0.12f, 0), Vec3(0.15f, 0.05f, 0.06f)), Vec3(0.9f, 0.9f, 0.85f));
    r.emisivo(0);

    // mobiliario y escombros
    r.brillo(0.25f);
    for (const auto& b : f.cuerpos) dibujarCuerpo(r, b);

}

void Escenario::dibujarTransparentes(Renderizador& r, float tiempo) {
    (void)tiempo;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    r.brillo(1.2f);
    r.alfa(0.28f);
    for (const auto& v : ventanas) {
        if (v.rota) continue;
        Vec3 m = v.paraleloX ? Vec3(v.ancho / 2, 0.6f, 0.01f) : Vec3(0.01f, 0.6f, v.ancho / 2);
        r.dibujarCaja(AABB::desdeCentro(v.centro, m), Vec3(0.62f, 0.80f, 0.92f));
    }
    r.alfa(1.0f);
    r.brillo(0.2f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

// Texto 3D con la fuente vectorial de freeglut (sin shader)
static void textoTrazo(const std::string& s, const Vec3& c, int dir, float alto, const Vec3& col, float separacion = 0.03f) {
    glPushMatrix();
    glTranslatef(c.x, c.y, c.z);
    float ang = dir == 0 ? 90.0f : dir == 1 ? -90.0f : dir == 2 ? 0.0f : 180.0f;
    glRotatef(ang, 0, 1, 0);
    glTranslatef(0, 0, separacion);
    if (HUD::fuenteCargada()) {                 // tipografía del atlas (también en la web)
        HUD::textoPlano(s, alto, col);
        glPopMatrix();
        return;
    }
    const float H = 119.05f;
    float esc = alto / H;
    float w = glutStrokeLength(GLUT_STROKE_ROMAN, (const unsigned char*)s.c_str());
    glScalef(esc, esc, esc);
    glTranslatef(-w / 2, -H * 0.36f, 0);
    glColor3f(col.x, col.y, col.z);
    glutStrokeString(GLUT_STROKE_ROMAN, (const unsigned char*)s.c_str());
    glPopMatrix();
}

void Escenario::dibujarTextos() {
    glLineWidth(2.0f);
    const Vec3 blanco(1, 1, 1);
    textoTrazo("SALIDA A", salidas[0].cartel, salidas[0].dirCartel, 0.16f, blanco);
    textoTrazo("SALIDA B", salidas[1].cartel, salidas[1].dirCartel, 0.16f, blanco);
    for (const auto& z : zonas) {
        textoTrazo("ZONA", z.cartel + Vec3(0, 0.07f, 0), z.dirCartel, 0.09f, blanco);
        textoTrazo("SEGURA", z.cartel + Vec3(0, -0.08f, 0), z.dirCartel, 0.075f, blanco);
    }
    const Vec3 poste(puntoReunion.max.x - 0.1f, 0, puntoReunion.max.z - 0.1f);
    textoTrazo("PUNTO DE", poste + Vec3(0, 2.45f, 0.08f), 2, 0.15f, blanco);
    textoTrazo("REUNION", poste + Vec3(0, 2.22f, 0.08f), 2, 0.15f, blanco);
    textoTrazo("PUNTO DE", poste + Vec3(0.08f, 2.45f, 0), 0, 0.15f, blanco);
    textoTrazo("REUNION", poste + Vec3(0.08f, 2.22f, 0), 0, 0.15f, blanco);
    glLineWidth(1.0f);
}

// Cable eléctrico colgando del cielo raso hasta el piso, con la punta pelada
void Escenario::dibujarPeligros(float tiempo) {
    if (!cableActivo) return;
    // poste de alumbrado inclinado y el cable que cae de su extremo
    const Vec3 base = cablePos + Vec3(-1.6f, 0, -0.6f), cima = base + Vec3(0.9f, 4.2f, 0.3f);
    glLineWidth(9.0f);
    glColor3f(0.45f, 0.45f, 0.47f);
    glBegin(GL_LINES); glVertex3f(base.x, base.y, base.z); glVertex3f(cima.x, cima.y, cima.z); glEnd();
    glLineWidth(3.0f);
    glColor3f(0.08f, 0.08f, 0.08f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 16; ++i) {
        float u = i / 16.0f;
        Vec3 p = cima + (cablePos + Vec3(0.25f, 0, 0.1f) - cima) * u;
        float balanceo = 0.08f * std::sin(tiempo * 1.7f + u * 3.0f) * (1 - u);
        p.y = std::max(0.02f, p.y - 0.6f * std::sin(PI_F * u));
        glVertex3f(p.x + balanceo, p.y, p.z);
    }
    glVertex3f(cablePos.x + 0.25f, 0.03f, cablePos.z + 0.1f);
    glEnd();
    glPointSize(6.0f);
    glBegin(GL_POINTS);
    float pulso = 0.5f + 0.5f * std::sin(tiempo * 40.0f);
    glColor3f(1.0f, 0.75f + 0.25f * pulso, 0.3f);
    glVertex3f(cablePos.x + 0.25f, 0.05f, cablePos.z + 0.1f);
    glEnd();
    glPointSize(1);
    glLineWidth(1);
}

void Escenario::dibujarParticulas() {
    if (particulas.empty()) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (int tipo = 0; tipo < 5; ++tipo) {
        glPointSize(tipo == 0 ? 2.5f : tipo == 1 ? 7.0f : tipo == 4 ? 5.0f : 3.0f);
        if (tipo == 3) glBlendFunc(GL_SRC_ALPHA, GL_ONE);     // chispas: mezcla aditiva
        if (tipo == 4) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBegin(GL_POINTS);
        for (const auto& q : particulas) {
            if (q.tipo != tipo) continue;
            float a = tipo == 4 ? std::min(1.0f, q.vida) : limitar(q.vida / q.vidaMax, 0, 1) * (tipo == 1 ? 0.35f : tipo == 3 ? 1.0f : 0.8f);
            glColor4f(q.color.x, q.color.y, q.color.z, a);
            glVertex3f(q.p.x, q.p.y, q.p.z);
        }
        glEnd();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glPointSize(1);
}

// ---------------------------------------------------------------------
//  Consultas
// ---------------------------------------------------------------------
int Escenario::zonaSeguraEn(const Vec3& p) const {
    for (int i = 0; i < (int)zonas.size(); ++i) if (zonas[i].area.contieneXZ(p)) return i;
    return -1;
}

int Escenario::salidaEn(const Vec3& p) const {
    for (int i = 0; i < (int)salidas.size(); ++i) if (salidas[i].umbral.contieneXZ(p)) return i;
    return -1;
}

const Sala* Escenario::salaEn(const Vec3& p) const {
    for (const auto& s : salas) if (s.area.contieneXZ(p)) return &s;
    return nullptr;
}

std::string Escenario::zonaRiesgo(const Vec3& p, const MundoFisico& f) const {
    if (!dentroEdificio(p)) return "";
    for (const auto& v : ventanas) if (distanciaXZ(p, v.centro) < 1.4f) return "junto a una ventana";
    for (const auto& b : f.cuerpos) {
        if (!b.activo || b.volcado) continue;
        if (b.tipo != T_ESTANTE && b.tipo != T_ARCHIVADOR) continue;
        AABB c = b.caja();
        float dx = std::max(std::max(c.min.x - p.x, 0.0f), p.x - c.max.x);
        float dz = std::max(std::max(c.min.z - p.z, 0.0f), p.z - c.max.z);
        if (std::sqrt(dx * dx + dz * dz) < 1.0f) return b.tipo == T_ESTANTE ? "junto a un estante alto" : "junto a un archivador";
    }
    return "";
}

// =====================================================================
//  Peligros exteriores y punto de reunión
//  Radios de peligro: un poste se desploma entero (radio = altura + 0,5 m); de los
//  árboles caen ramas dentro de la copa (radio = copa + margen); de la fachada caen
//  elementos hasta su altura + 1,75 m; el cable electrocuta a 2,5 m.
// =====================================================================
const char* Escenario::nombrePeligro(int tipo) const {
    switch (tipo) {
    case PE_POSTE: return "un poste de luz";
    case PE_ARBOL: return "un árbol";
    case PE_FACHADA: return "la fachada del salón";
    default: return "el cable eléctrico";
    }
}

// Distancia (m) al borde del radio de peligro más cercano; negativa si p está dentro.
float Escenario::distanciaPeligro(const Vec3& p, int* tipo) const {
    float mejor = 1e9f;
    int t = -1;
    for (const auto& z : peligros) {
        float d = distanciaXZ(p, z.c) - z.radio;
        if (d < mejor) { mejor = d; t = z.tipo; }
    }
    // fachada: a menos de su altura + 1,75 m de los muros (por fuera)
    if (!dentroEdificio(p)) {
        float dx = std::max(std::max(edificio.min.x - p.x, 0.0f), p.x - edificio.max.x);
        float dz = std::max(std::max(edificio.min.z - p.z, 0.0f), p.z - edificio.max.z);
        float d = std::sqrt(dx * dx + dz * dz) - (altura + 1.75f);
        if (d < mejor) { mejor = d; t = PE_FACHADA; }
    }
    if (tipo) *tipo = t;
    return mejor;
}

// Árboles, fachada y cable se conocen al construir; luego se busca en el parque el
// rectángulo transitable de 5 × 4 m con la mayor holgura respecto de todos ellos.
void Escenario::elegirPuntoReunion() {
    peligros.clear();
    for (const auto& o : obstaculosParque) {           // troncos del parque (cajas de 0,44 m y 2 m de alto)
        Vec3 m = o.mitad();
        if (std::fabs(o.max.y - 2.0f) < 0.05f && m.x < 0.3f && m.z < 0.3f)
            peligros.push_back({o.centro(), 3.0f, PE_ARBOL});     // copa del pino de ~2 m de radio + margen (caen ramas)
    }
    for (const auto& a : arbolesOtono) peligros.push_back({a.pos, 3.8f, PE_ARBOL});   // copa de ~3,6 m
    peligros.push_back({cablePos, 2.5f, PE_CABLE});
    if (terreno.vacio()) return;
    const float W = 5.0f, D = 4.0f;
    float mejor = -1e9f;
    Vec3 elegido = puntoReunion.centro();
    for (float cz = -15.0f; cz <= 14.0f; cz += 0.5f)
        for (float cx = -18.0f; cx <= 18.0f; cx += 0.5f) {
            AABB r(Vec3(cx - W / 2, 0, cz - D / 2), Vec3(cx + W / 2, 0.1f, cz + D / 2));
            bool libre = true;
            for (float z = r.min.z; z <= r.max.z && libre; z += terreno.tam)
                for (float x = r.min.x; x <= r.max.x && libre; x += terreno.tam) {
                    int i = (int)((x - terreno.x0) / terreno.tam), j = (int)((z - terreno.z0) / terreno.tam);
                    if (i < 0 || j < 0 || i >= terreno.W || j >= terreno.H) { libre = false; break; }
                    if (terreno.tipo[j * terreno.W + i] || std::fabs(terreno.h[j * terreno.W + i]) > 0.2f) libre = false;
                }
            for (const auto& o : obstaculosParque) if (libre && o.inflado(0.3f).intersecta(AABB(r.min - Vec3(0, 1, 0), r.max + Vec3(0, 1, 0)))) libre = false;
            if (!libre) continue;
            // holgura: el peor de los cuatro vértices y el centro
            float h = 1e9f;
            for (Vec3 q : {r.centro(), r.min, r.max, Vec3(r.min.x, 0, r.max.z), Vec3(r.max.x, 0, r.min.z)})
                h = std::min(h, distanciaPeligro(q));
            float puntaje = h - 0.01f * distanciaXZ(r.centro(), Vec3(2.0f, 0, SZ0));   // a igual holgura, más cerca
            if (puntaje > mejor) { mejor = puntaje; elegido = r.centro(); holguraReunion = h; }
        }
    puntoReunion = AABB(Vec3(elegido.x - W / 2, 0, elegido.z - D / 2), Vec3(elegido.x + W / 2, 0.1f, elegido.z + D / 2));
}

// Postes de luz de 6 m en la plaza, el estacionamiento, la vereda y el parque. Su
// radio de caída (altura + 0,5 m) nunca alcanza el punto de reunión: es la regla que
// lo hace seguro. Se colocan después de elegirlo y solo sobre suelo transitable.
void Escenario::colocarPostes() {
    postes.clear();
    const float candidatos[][2] = {
        {-7.0f, 16.9f}, {4.6f, 16.9f}, {8.9f, 22.5f}, {8.9f, 29.2f}, {14.8f, 24.8f}, {14.8f, 17.4f},
        {-17.0f, 12.0f}, {-8.5f, 13.0f}, {4.0f, 13.5f}, {15.5f, 12.0f}, {-18.0f, 2.0f}, {-6.0f, 4.0f},
        {17.5f, -2.0f}, {-12.0f, -5.0f}, {0.5f, -4.0f}, {-17.0f, -9.0f}, {-9.0f, -15.0f}, {3.0f, -14.5f}, {14.0f, -13.5f}};
    for (auto& c : candidatos) {
        Vec3 b(c[0], 0, c[1]);
        // suelo firme (no agua ni bancas) y sin alcanzar el punto de reunión al caer
        bool ok = true;
        if (!terreno.vacio() && std::fabs(b.x) < 20.4f && std::fabs(b.z) < 16.6f) {
            int i = (int)((b.x - terreno.x0) / terreno.tam), j = (int)((b.z - terreno.z0) / terreno.tam);
            if (i < 0 || j < 0 || i >= terreno.W || j >= terreno.H || terreno.tipo[j * terreno.W + i]) ok = false;
        }
        for (const auto& o : obstaculosParque) if (o.inflado(0.4f).contieneXZ(b)) ok = false;
        float dx = std::max(std::max(puntoReunion.min.x - b.x, 0.0f), b.x - puntoReunion.max.x);
        float dz = std::max(std::max(puntoReunion.min.z - b.z, 0.0f), b.z - puntoReunion.max.z);
        if (std::sqrt(dx * dx + dz * dz) < 6.0f + 2.0f) ok = false;
        if (!ok) continue;
        Poste p; p.base = b;
        postes.push_back(p);
        peligros.push_back({b, p.altura + 0.5f, PE_POSTE});
        soloColision.push_back(AABB(b - Vec3(0.12f, 0, 0.12f), b + Vec3(0.12f, p.altura, 0.12f)));
    }
    // holgura final y el peligro que la define (para explicarlo en el juego)
    int tipo = -1;
    float h = 1e9f;
    for (Vec3 q : {puntoReunion.centro(), puntoReunion.min, puntoReunion.max,
                   Vec3(puntoReunion.min.x, 0, puntoReunion.max.z), Vec3(puntoReunion.max.x, 0, puntoReunion.min.z)}) {
        int t; float d = distanciaPeligro(q, &t);
        if (d < h) { h = d; tipo = t; }
    }
    holguraReunion = h;
    peligroCercanoReunion = nombrePeligro(tipo);
    // distancia real del área a cada tipo de peligro (lo que se explica al usuario)
    auto distRect = [&](const Vec3& c) {
        float dx = std::max(std::max(puntoReunion.min.x - c.x, 0.0f), c.x - puntoReunion.max.x);
        float dz = std::max(std::max(puntoReunion.min.z - c.z, 0.0f), c.z - puntoReunion.max.z);
        return std::sqrt(dx * dx + dz * dz);
    };
    float dArbol = 1e9f, rArbol = 0, dPoste = 1e9f;
    for (const auto& z : peligros) {
        float d = distRect(z.c);
        if (z.tipo == PE_ARBOL && d < dArbol) { dArbol = d; rArbol = z.radio; }
        if (z.tipo == PE_POSTE && d < dPoste) dPoste = d;
    }
    float dSalon = std::max(0.0f, puntoReunion.max.z < edificio.min.z ? edificio.min.z - puntoReunion.max.z : 0.0f);
    char b[320];
    std::snprintf(b, sizeof(b), "Punto de reunión en campo abierto: el árbol más cercano está a %.0f m (sus ramas alcanzan %.1f m), "
                                "el poste más cercano a %.0f m (mide 6 m) y el salón a %.0f m.", dArbol, rArbol, dPoste, dSalon);
    justificacionReunion = b;
    std::printf("[Escenario] %s (centro %.1f, %.1f; %d postes)\n", b, puntoReunion.centro().x, puntoReunion.centro().z, (int)postes.size());
}

// Barra rígida que pivota en su base: θ'' = (3g / 2L)·sen θ
void Escenario::pasoPostes(float dt, float intens, MundoFisico& f, const Vec3& posJug) {
    relojPostes += dt;
    for (int idx = 0; idx < (int)postes.size(); ++idx) {
        Poste& p = postes[idx];
        if (p.caido || p.recostado) continue;
        if (!p.cayendo && p.tAviso < 0 && p.sobreAuto >= 0) {   // caída programada sobre el auto
            if (relojPostes >= p.tProgramado) {
                Vec3 h = autos[p.sobreAuto].pos - p.base; h.y = 0;
                p.dir = normalizar(h);
                p.tAviso = 0;
                posteAvisando = idx;
                sonidos.push_back({S_CRUJIDO, 1.0f, p.base + Vec3(0, 2, 0)});
            }
            continue;
        }
        if (!p.cayendo && p.tAviso < 0) {
            // tasa de falla (1/s): un poste dañado puede ceder aunque ya no tiemble; el
            // temblor la multiplica, y quien pasa bajo él es quien corre el riesgo
            // (≈ la mitad de los frágiles aguanta el sismo y cede después)
            float tasa = (p.fragil ? 0.02f : 0.002f) + intens * (p.fragil ? 0.05f : 0.01f);
            float dj = distanciaXZ(posJug, p.base);
            if (dj < p.altura + 1.5f) tasa *= 6.0f;
            if (aleatorio(0, 1) < dt * tasa) {
                p.tAviso = 0;
                if (dj < p.altura + 1.0f && aleatorio(0, 1) < 0.7f) {     // cae hacia quien está debajo
                    Vec3 h = posJug - p.base; h.y = 0;
                    float a = std::atan2(h.z, h.x) + aleatorio(-0.45f, 0.45f);
                    p.dir = Vec3(std::cos(a), 0, std::sin(a));
                } else {
                    float a = aleatorio(0, 2 * PI_F);
                    p.dir = Vec3(std::cos(a), 0, std::sin(a));
                }
                posteAvisando = idx;
                sonidos.push_back({S_CRUJIDO, 1.0f, p.base + Vec3(0, 2, 0)});
            }
            continue;
        }
        if (!p.cayendo) {                               // aviso: cruje, chispea y se tambalea
            p.tAviso += dt;
            p.theta = 0.035f * (0.5f + 0.5f * std::sin(p.tAviso * 22.0f)) * (0.4f + p.tAviso);
            if (aleatorio(0, 1) < dt * 8.0f && particulas.size() < 4000) {
                Particula q; q.p = p.base + p.dir * (p.altura * std::sin(p.theta)) + Vec3(0, p.altura * std::cos(p.theta), 0);
                q.v = Vec3(aleatorio(-1.5f, 1.5f), aleatorio(0.5f, 2), aleatorio(-1.5f, 1.5f));
                q.vida = q.vidaMax = aleatorio(0.2f, 0.5f); q.tam = 3; q.color = Vec3(1, 0.85f, 0.4f); q.tipo = 3;
                particulas.push_back(q);
            }
            if (p.tAviso > 0.7f && p.tAviso - dt <= 0.7f) sonidos.push_back({S_CRUJIDO, 1.0f, p.base + Vec3(0, 1, 0)});
            if (p.tAviso >= 1.4f) { p.cayendo = true; p.theta = std::max(p.theta, 0.06f); p.omega = 0.2f; }
            continue;
        }
        Vec3 toque;
        if (avanzarCaida(p, dt, f, &toque)) {
            // ¿cayó sobre un auto? lo aplasta y el poste sigue hasta apoyarse en el techo hundido
            Auto* aplastado = nullptr;
            for (auto& a : autos) {
                if (a.destruido || a.idxSolo < 0 || (size_t)(muros.size() + a.idxSolo) >= f.estaticos.size()) continue;
                if (f.estaticos[muros.size() + a.idxSolo].inflado(0.2f).contieneXZ(toque)) { aplastado = &a; break; }
            }
            if (aplastado) {
                destruirAuto(*aplastado, f, toque);
                // el poste descansa sobre el techo hundido (~0,97 m + su radio), sobre el eje
                // del auto que cruza: θ con  s·sen θ = d  y  s·cos θ = h
                Vec3 rel = aplastado->pos - p.base; rel.y = 0;
                float d = std::max(0.5f, punto(rel, p.dir));
                p.theta = std::atan2(d, 1.47f * 0.66f + 0.09f);
                p.cayendo = false; p.recostado = true; p.omega = 0; ++postesRecostados;
                const Vec3 eje = p.dir * std::sin(p.theta) + Vec3(0, std::cos(p.theta), 0);
                for (float s = 0.3f; s < p.altura; s += 0.3f) {      // la parte baja estorba el paso
                    Vec3 c = p.base + eje * s;
                    if (c.y > 2.0f) continue;
                    f.obstaculosPersonas.push_back(AABB(c - Vec3(0.13f, c.y, 0.13f), c + Vec3(0.13f, 0.1f, 0.13f)));
                }
                continue;
            }
            p.cayendo = false; p.recostado = true; p.omega = 0; ++postesRecostados;
            sonidos.push_back({S_IMPACTO_FUERTE, 1.0f, toque});
            sonidos.push_back({S_VIDRIO, 0.5f, toque});
            for (int i = 0; i < 18 && particulas.size() < 4000; ++i) {
                Particula q; q.p = toque;
                q.v = Vec3(aleatorio(-2, 2), aleatorio(0.5f, 2.5f), aleatorio(-2, 2));
                q.vida = q.vidaMax = aleatorio(0.3f, 0.7f); q.tam = 3; q.color = Vec3(1, 0.85f, 0.4f); q.tipo = 3;
                particulas.push_back(q);
            }
            if (toque.y > altura - 0.2f)                    // golpeó el techo: se sueltan tejas
                for (int i = 0; i < 3; ++i) soltarTeja(f, toque + Vec3(aleatorio(-0.3f, 0.3f), 0.1f, aleatorio(-0.3f, 0.3f)), Vec3(0, 0, 0));
            for (auto& a : autos)
                if (distanciaXZ(a.pos, toque) < 3.0f && !a.alarma) { a.alarma = true; sonidos.push_back({S_ALARMA_AUTO, 1.0f, a.pos}); }
            // la parte baja del poste recostado es un obstáculo para las personas
            const Vec3 eje = p.dir * std::sin(p.theta) + Vec3(0, std::cos(p.theta), 0);
            for (float s = 0.3f; s < p.altura; s += 0.3f) {
                Vec3 c = p.base + eje * s;
                if (c.y > 2.0f) break;
                f.obstaculosPersonas.push_back(AABB(c - Vec3(0.13f, c.y, 0.13f), c + Vec3(0.13f, 0.1f, 0.13f)));
            }
            continue;
        }
        if (p.theta >= PI_F / 2) {
            p.theta = PI_F / 2; p.caido = true; p.cayendo = false;
            CuerpoRigido b;
            b.tipo = T_VIGA;
            Vec3 c = p.base + p.dir * (p.altura / 2);
            bool enX = std::fabs(p.dir.x) > std::fabs(p.dir.z);
            b.mitad = enX ? Vec3(p.altura / 2 * std::fabs(p.dir.x), 0.09f, 0.12f) : Vec3(0.12f, 0.09f, p.altura / 2 * std::fabs(p.dir.z));
            b.pos = Vec3(c.x, 0.09f, c.z);
            b.masa = 180; b.mu = 0.8f; b.color = Vec3(0.45f, 0.45f, 0.47f); b.dormido = true; b.apoyado = true;
            f.agregar(b);
            Vec3 punta = p.base + p.dir * p.altura;
            sonidos.push_back({S_DERRUMBE, 1.0f, punta});
            sonidos.push_back({S_VIDRIO, 0.6f, punta});
            polvoEn(punta, 40, 0.6f);
            for (int i = 0; i < 25 && particulas.size() < 4000; ++i) {     // chispas de la luminaria
                Particula q; q.p = punta + Vec3(0, 0.2f, 0);
                q.v = Vec3(aleatorio(-2, 2), aleatorio(1, 3), aleatorio(-2, 2));
                q.vida = q.vidaMax = aleatorio(0.3f, 0.8f); q.tam = 3; q.color = Vec3(1, 0.85f, 0.4f); q.tipo = 3;
                particulas.push_back(q);
            }
            for (auto& a : autos)                        // un auto cercano activa su alarma
                if (distanciaXZ(a.pos, punta) < 4.0f && !a.alarma) { a.alarma = true; sonidos.push_back({S_ALARMA_AUTO, 1.0f, a.pos}); }
        }
    }
}

// Barra rígida que pivota en su base: θ'' = (3g / 2L)·sen θ. Avanza en subpasos y se
// detiene justo antes de tocar una estructura (devuelve true y el punto de contacto).
bool Escenario::avanzarCaida(Poste& p, float dt, const MundoFisico& f, Vec3* toque) const {
    p.omega += 1.5f * GRAV / p.altura * std::sin(p.theta) * dt;
    float siguiente = std::min(PI_F / 2, p.theta + p.omega * dt);
    for (int k = 1; k <= 4; ++k) {                       // subpasos: no atraviesa muros delgados
        float th = p.theta + (siguiente - p.theta) * (k / 4.0f);
        if (posteChoca(p, th, f, toque)) return true;
        p.theta = th;
    }
    return false;
}

// Un poste cayó sobre el auto: techo hundido (su caja de colisión baja a 0,95 m),
// vidrios rotos alrededor, polvo, chispas y la alarma
void Escenario::destruirAuto(Auto& a, MundoFisico& f, const Vec3& golpe) {
    a.destruido = true;
    AABB& caja = f.estaticos[muros.size() + a.idxSolo];
    caja.max.y = 0.95f;
    if (!a.alarma) { a.alarma = true; sonidos.push_back({S_ALARMA_AUTO, 1.0f, a.pos}); }
    sonidos.push_back({S_IMPACTO_FUERTE, 1.0f, golpe});
    sonidos.push_back({S_VIDRIO, 1.0f, golpe});
    sonidos.push_back({S_DERRUMBE, 0.6f, golpe});
    polvoEn(Vec3(a.pos.x, 1.0f, a.pos.z), 70, 1.2f);
    for (int i = 0; i < 30 && particulas.size() < 4000; ++i) {
        Particula q; q.p = golpe + Vec3(0, 0.1f, 0);
        q.v = Vec3(aleatorio(-2.5f, 2.5f), aleatorio(0.5f, 3), aleatorio(-2.5f, 2.5f));
        q.vida = q.vidaMax = aleatorio(0.3f, 0.9f); q.tam = 3; q.color = Vec3(1, 0.85f, 0.4f); q.tipo = 3;
        particulas.push_back(q);
    }
    // vidrios del parabrisas y las ventanas en el suelo, a ambos lados del auto
    const float c = std::cos(a.yaw * PI_F / 180.0f), s = std::sin(a.yaw * PI_F / 180.0f);
    for (float lado : {-1.0f, 1.0f}) {
        Vec3 l = a.pos + Vec3(c, 0, -s) * (1.25f * lado);
        vidrios.push_back(AABB(l - Vec3(0.45f, 0, 0.45f), l + Vec3(0.45f, 0.02f, 0.45f)));
    }
}

bool Escenario::posteChoca(const Poste& p, float theta, const MundoFisico& f, Vec3* contacto) const {
    const Vec3 eje = p.dir * std::sin(theta) + Vec3(0, std::cos(theta), 0);
    const float r = 0.1f;
    auto dentro = [&](const AABB& b, const Vec3& c) {
        return c.x > b.min.x - r && c.x < b.max.x + r && c.z > b.min.z - r && c.z < b.max.z + r && c.y > b.min.y && c.y < b.max.y + r;
    };
    for (float s = 0.5f; s <= p.altura + 0.6f; s += 0.2f) {   // el brazo de la luminaria sobresale ~0,6 m
        Vec3 c = p.base + eje * std::min(s, p.altura);
        if (s > p.altura) c += p.dir * (s - p.altura);
        // techo a dos aguas (no es un sólido del motor físico)
        if (std::fabs(c.x) < xAlero && c.z > zAlero0 && c.z < zAlero1 &&
            c.y < yAlero + (yCumbrera - yAlero) * (1.0f - std::fabs(c.x) / xAlero) + 0.1f && c.y > altura - 0.3f) {
            if (contacto) *contacto = c;
            return true;
        }
        for (const AABB& b : f.estaticos) {
            if (p.base.x >= b.min.x && p.base.x <= b.max.x && p.base.z >= b.min.z && p.base.z <= b.max.z) continue;   // su propia columna
            if (dentro(b, c)) { if (contacto) *contacto = c; return true; }
        }
        if (c.y < 1.6f)                                       // bancas, mesas, juegos (no el agua)
            for (const AABB& b : solidosParque) if (dentro(b, c)) { if (contacto) *contacto = c; return true; }
    }
    return false;
}

bool Escenario::posteGolpea(const Vec3& q, float alto, unsigned bit) {
    if (dentroEdificio(q)) return false;                     // el techo y los muros protegen
    for (auto& p : postes) {
        if (!p.cayendo || (p.golpes & bit)) continue;
        // punto del poste más cercano a la vertical de q
        Vec3 eje = p.dir * std::sin(p.theta) + Vec3(0, std::cos(p.theta), 0);
        Vec3 r = Vec3(q.x, 0, q.z) - p.base;
        float s = limitar(punto(Vec3(r.x, 0, r.z), Vec3(p.dir.x, 0, p.dir.z)) / std::max(0.05f, std::sin(p.theta)), 0, p.altura);
        Vec3 c = p.base + eje * s;
        // el poste (y su brazo con la luminaria) alcanza ~0,5 m alrededor de su eje
        if (distanciaXZ(c, q) < 0.5f && c.y < q.y + alto + 0.1f && c.y > q.y) { p.golpes |= bit; return true; }
    }
    return false;
}
