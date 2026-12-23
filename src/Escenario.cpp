// =====================================================================
//  Escenario.cpp — Construcción de la edificación, mobiliario y eventos
// =====================================================================
#include "Escenario.h"
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <cstdio>

enum { M_PUPITRE, M_MESA, M_ESTANTE, M_MONITOR, M_ARCHIVADOR, M_LAMPARA, M_BANCA, M_MACETA, M_MOSTRADOR, M_TOTAL };
static const char* NOMBRES_MODELO[M_TOTAL] = {
    "pupitre", "mesa", "estante", "monitor", "archivador", "lampara", "banca", "maceta", "mostrador"};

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
            decoracion.push_back({AABB(Vec3(x - e - 0.04f, 0.88f, h.x), Vec3(x + e + 0.04f, 0.92f, h.y)), Vec3(0.5f, 0.5f, 0.52f)});
        }
        cursor = h.y;
    }
    if (cursor < z1) muros.push_back({AABB(Vec3(x - e, 0, cursor), Vec3(x + e, altura, z1)), color});
}

void Escenario::construirEstructura() {
    muros.clear(); decoracion.clear(); salas.clear(); zonas.clear(); salidas.clear();
    ventanas.clear(); lamparas.clear(); flechas.clear(); arboles.clear(); soloColision.clear();
    piso.clear(); techo.clear(); exterior.clear(); cerco.clear(); lucesEmergencia.clear();

    // ---------------- muros perimetrales ----------------
    muroX(0.0f, 0, 24, {Vec3(1.8f, 3.2f, 1), Vec3(5.3f, 6.7f, 1), Vec3(12.3f, 13.7f, 1),
                        Vec3(16.6f, 18.0f, 1), Vec3(19.0f, 21.0f, 0), Vec3(22.2f, 23.6f, 1)}, COLOR_MURO_EXT);
    muroX(16.0f, 0, 24, {Vec3(1.3f, 2.7f, 1), Vec3(4.8f, 6.2f, 1), Vec3(9.3f, 10.7f, 1),
                         Vec3(12.8f, 14.2f, 1), Vec3(17.3f, 18.7f, 1), Vec3(20.8f, 22.2f, 1)}, COLOR_MURO_EXT);
    muroZ(0.0f, 0, 16, {Vec3(2.5f, 3.9f, 1), Vec3(7.1f, 8.9f, 0)}, COLOR_MURO_EXT);
    muroZ(24.0f, 0, 16, {Vec3(3.0f, 4.4f, 1), Vec3(12.0f, 13.4f, 1)}, COLOR_MURO_EXT);
    // ---------------- muros interiores ----------------
    muroX(7.0f, 0, 24, {Vec3(7.2f, 8.4f, 0), Vec3(12.6f, 13.8f, 0), Vec3(17.5f, 22.5f, 0)}, COLOR_MURO_INT);
    muroX(9.0f, 0, 24, {Vec3(3.0f, 4.2f, 0), Vec3(11.0f, 12.2f, 0), Vec3(19.5f, 20.7f, 0)}, COLOR_MURO_INT);
    muroZ(8.0f, 9, 16, {}, COLOR_MURO_INT);
    muroZ(16.0f, 9, 16, {}, COLOR_MURO_INT);
    muroZ(10.0f, 0, 7, {}, COLOR_MURO_INT);
    muroZ(16.0f, 0, 7, {}, COLOR_MURO_INT);

    // ---------------- columnas (elementos estructurales) ----------------
    const float cols[][2] = {{0,0},{10,0},{16,0},{24,0},{0,7},{10,7},{16,7},{24,7},
                             {0,9},{8,9},{16,9},{24,9},{0,16},{8,16},{16,16},{24,16}};
    for (auto& c : cols)
        muros.push_back({AABB(Vec3(c[0] - 0.25f, 0, c[1] - 0.25f), Vec3(c[0] + 0.25f, altura, c[1] + 0.25f)), COLOR_COLUMNA});

    // ---------------- salas ----------------
    salas = {{"Aula 101", AABB(Vec3(0, 0, 9), Vec3(8, 3, 16))},
             {"Aula 102", AABB(Vec3(8, 0, 9), Vec3(16, 3, 16))},
             {"Laboratorio", AABB(Vec3(16, 0, 9), Vec3(24, 3, 16))},
             {"Pasillo", AABB(Vec3(0, 0, 7), Vec3(24, 3, 9))},
             {"Biblioteca", AABB(Vec3(0, 0, 0), Vec3(10, 3, 7))},
             {"Oficina", AABB(Vec3(10, 0, 0), Vec3(16, 3, 7))},
             {"Hall", AABB(Vec3(16, 0, 0), Vec3(24, 3, 7))}};

    // ---------------- zonas seguras internas (junto a columnas, lejos de ventanas) ----------------
    auto zona = [&](float x0, float z0, float x1, float z1, const char* sala, float cx, float cz) {
        ZonaSegura zs;
        zs.area = AABB(Vec3(x0, 0, z0), Vec3(x1, 0.05f, z1));
        zs.sala = sala;
        // el cartel va en el muro junto a la columna, sobre la zona
        Vec3 c3 = zs.area.centro();
        (void)cx;
        zs.dirCartel = c3.z > cz ? 2 : 3;
        zs.cartel = Vec3(c3.x, 1.9f, cz + signo(c3.z - cz) * 0.13f);
        zonas.push_back(zs);
    };
    zona(6.5f, 9.3f, 7.7f, 10.45f, "Aula 101", 8, 9);
    zona(8.3f, 9.3f, 9.5f, 10.45f, "Aula 102", 8, 9);
    zona(14.5f, 9.3f, 15.7f, 10.45f, "Aula 102", 16, 9);
    zona(16.3f, 9.3f, 17.5f, 10.45f, "Laboratorio", 16, 9);
    zona(22.5f, 9.3f, 23.7f, 10.45f, "Laboratorio", 24, 9);
    zona(8.6f, 5.55f, 9.75f, 6.7f, "Biblioteca", 10, 7);
    zona(8.6f, 0.3f, 9.75f, 1.45f, "Biblioteca", 10, 0);
    zona(14.6f, 5.55f, 15.75f, 6.7f, "Oficina", 16, 7);
    zona(16.3f, 5.55f, 17.45f, 6.7f, "Hall", 16, 7);
    zona(22.55f, 5.55f, 23.7f, 6.7f, "Hall", 24, 7);

    // ---------------- salidas ----------------
    salidas.push_back({"Salida A (oeste)", AABB(Vec3(-0.4f, 0, 7.1f), Vec3(0.4f, 3, 8.9f)), Vec3(0.13f, 2.6f, 8.0f), 0, Vec3(-1.5f, 0, 8.0f)});
    salidas.push_back({"Salida B (sur)", AABB(Vec3(19.0f, 0, -0.4f), Vec3(21.0f, 3, 0.4f)), Vec3(20.0f, 2.6f, 0.13f), 2, Vec3(20.0f, 0, -1.5f)});
    decoracion.push_back({AABB(Vec3(-0.12f, 0, 7.1f), Vec3(0.12f, 0.02f, 8.9f)), VERDE_SEGURIDAD});
    decoracion.push_back({AABB(Vec3(19.0f, 0, -0.12f), Vec3(21.0f, 0.02f, 0.12f)), VERDE_SEGURIDAD});

    // ---------------- pizarras ----------------
    decoracion.push_back({AABB(Vec3(0.1f, 0.9f, 10.6f), Vec3(0.14f, 2.1f, 14.4f)), Vec3(0.95f, 0.96f, 0.95f)});
    decoracion.push_back({AABB(Vec3(8.1f, 0.9f, 10.6f), Vec3(8.14f, 2.1f, 14.4f)), Vec3(0.95f, 0.96f, 0.95f)});
    decoracion.push_back({AABB(Vec3(16.1f, 0.9f, 10.6f), Vec3(16.14f, 2.1f, 14.4f)), Vec3(0.20f, 0.32f, 0.25f)});

    // ---------------- luminarias colgantes (osciladores) ----------------
    auto lamp = [&](float x, float z) { Lampara l; l.anclaje = Vec3(x, altura, z); l.L = 0.55f; lamparas.push_back(l); };
    for (float x0 : {0.0f, 8.0f, 16.0f}) { lamp(x0 + 2.7f, 12.5f); lamp(x0 + 5.3f, 12.5f); }
    lamp(3.3f, 3.5f); lamp(6.7f, 3.5f); lamp(13.0f, 3.5f); lamp(18.5f, 3.5f); lamp(21.5f, 3.5f);
    for (float x : {3.0f, 9.0f, 15.0f, 21.0f}) lamp(x, 8.0f);

    // ---------------- luces de emergencia (tras el corte de energía) ----------------
    Vec3 ce(0.80f, 0.82f, 0.72f);
    for (Vec3 p : {Vec3(0.6f, 2.7f, 8.0f), Vec3(6, 2.95f, 8), Vec3(12, 2.95f, 8), Vec3(18, 2.95f, 8),
                   Vec3(20, 2.7f, 0.6f), Vec3(20, 2.95f, 4.5f), Vec3(4, 2.95f, 12.5f), Vec3(12, 2.95f, 12.5f),
                   Vec3(20, 2.95f, 12.5f), Vec3(5, 2.95f, 3.5f), Vec3(13, 2.95f, 3.5f)})
        lucesEmergencia.push_back({p, ce * 0.55f});

    // ---------------- flechas de ruta de evacuación en el piso ----------------
    for (float x = 1.5f; x < 11.0f; x += 2.0f) flechas.push_back({Vec3(x, 0.013f, 8.0f), 180.0f});  // hacia -x
    for (float x = 13.0f; x < 19.5f; x += 2.0f) flechas.push_back({Vec3(x, 0.013f, 8.0f), 0.0f});   // hacia +x
    for (float z = 5.5f; z > 0.8f; z -= 1.8f) flechas.push_back({Vec3(20.0f, 0.013f, z), -90.0f});  // hacia -z
    for (float x = -1.5f; x > -6.0f; x -= 2.0f) flechas.push_back({Vec3(x, 0.013f, 6.0f), -90.0f}); // exterior oeste
    for (float x = 18.0f; x > -2.0f; x -= 3.0f) flechas.push_back({Vec3(x, 0.013f, -1.5f), 180.0f});// exterior sur

    // ---------------- piso, techo y exterior ----------------
    piso.push_back({AABB(Vec3(0, -0.2f, 0), Vec3(24, 0, 16)), Vec3(0.80f, 0.78f, 0.74f)});
    techo.push_back({AABB(Vec3(-0.2f, altura, -0.2f), Vec3(24.2f, altura + 0.25f, 16.2f)), Vec3(1.0f, 1.0f, 0.98f)});
    exterior.push_back({AABB(Vec3(-14, -0.3f, -14), Vec3(30, -0.01f, 22)), Vec3(0.33f, 0.55f, 0.24f)});
    // veredas y camino al punto de reunión (se dibujan con patrón de concreto)
    cerco.push_back({AABB(Vec3(-2.5f, -0.2f, -2.5f), Vec3(26.5f, -0.005f, 0)), Vec3(0.72f, 0.71f, 0.68f)});
    cerco.push_back({AABB(Vec3(-2.5f, -0.2f, 0), Vec3(0, -0.005f, 16)), Vec3(0.72f, 0.71f, 0.68f)});
    cerco.push_back({AABB(Vec3(-3.0f, -0.2f, -10.5f), Vec3(-2.5f, -0.005f, 6)), Vec3(0.72f, 0.71f, 0.68f)});
    // cerco perimétrico
    Vec3 cc(0.18f, 0.32f, 0.22f);
    muros.push_back({AABB(Vec3(-14.1f, 0, -14.1f), Vec3(30.1f, 1.2f, -13.9f)), cc});
    muros.push_back({AABB(Vec3(-14.1f, 0, 21.9f), Vec3(30.1f, 1.2f, 22.1f)), cc});
    muros.push_back({AABB(Vec3(-14.1f, 0, -14.1f), Vec3(-13.9f, 1.2f, 22.1f)), cc});
    muros.push_back({AABB(Vec3(29.9f, 0, -14.1f), Vec3(30.1f, 1.2f, 22.1f)), cc});
    // árboles (troncos sólidos)
    for (Vec3 p : {Vec3(-8, 0, 4), Vec3(-11, 0, 13), Vec3(27, 0, -6), Vec3(27.5f, 0, 10), Vec3(10, 0, -9),
                   Vec3(18, 0, 19.5f), Vec3(-6, 0, 19), Vec3(3, 0, -11), Vec3(-12, 0, -2), Vec3(24, 0, -11)}) {
        arboles.push_back({p, aleatorio(2.0f, 2.8f)});
        soloColision.push_back(AABB(Vec3(p.x - 0.18f, 0, p.z - 0.18f), Vec3(p.x + 0.18f, 2.0f, p.z + 0.18f)));
    }

    iniciosJugador = {Vec3(4.7f, 0, 13.25f), Vec3(12.7f, 0, 13.25f), Vec3(20.0f, 0, 12.65f),
                      Vec3(5.8f, 0, 3.6f), Vec3(12.5f, 0, 4.8f)};
}

// ---------------------------------------------------------------------
//  Mobiliario como cuerpos rígidos (dormidos hasta que el sismo los mueva)
// ---------------------------------------------------------------------
void Escenario::poblar(MundoFisico& f, Renderizador& r, unsigned semilla) {
    fijarSemilla(semilla);
    for (int i = 0; i < M_TOTAL; ++i) modelos[i] = r.modelo(NOMBRES_MODELO[i]);
    modeloLampara = modelos[M_LAMPARA];
    f.limpiar();
    f.estaticos.clear();
    for (const auto& m : muros) f.estaticos.push_back(m.caja);
    for (const auto& c : soloColision) f.estaticos.push_back(c);
    f.prepararEstaticos();

    // mitad en espacio del modelo (ancho, alto, profundidad) → se rota con yaw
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
    const Vec3 mPupitre(0.35f, 0.40f, 0.40f), mMesa(0.60f, 0.38f, 0.35f), mEstante(0.45f, 1.0f, 0.18f),
               mMonitor(0.25f, 0.225f, 0.08f), mArch(0.25f, 0.65f, 0.31f), mBanca(0.80f, 0.225f, 0.20f),
               mMaceta(0.26f, 0.635f, 0.26f), mMostrador(1.05f, 0.525f, 0.35f);
    const Vec3 madera(0.6f, 0.42f, 0.25f), metal(0.6f, 0.62f, 0.66f);

    // Aulas 101 y 102
    for (float x0 : {0.0f, 8.0f}) {
        for (float z : {11.0f, 12.5f, 14.0f})
            for (float dx : {2.6f, 4.0f, 5.4f, 6.8f})
                mueble(T_PUPITRE, modelos[M_PUPITRE], x0 + dx, z, mPupitre, 90, 12, 0.32f, madera, false);
        mueble(T_MESA, modelos[M_MESA], x0 + 1.2f, 12.5f, mMesa, 90, 25, 0.35f, madera, false);
        mueble(T_ESTANTE, modelos[M_ESTANTE], x0 + 7.68f, 14.6f, mEstante, -90, 60, 0.5f, madera, true);
    }
    // Laboratorio: mesas largas con monitores encima
    for (float z : {11.5f, 13.8f}) {
        int mesa = mueble(T_MESA, modelos[M_MESA], 20.0f, z, Vec3(1.2f, 0.38f, 0.4f), 0, 40, 0.5f, madera, false);
        for (float x : {19.0f, 20.0f, 21.0f}) {
            int m = mueble(T_MONITOR, modelos[M_MONITOR], x, z - 0.1f, mMonitor, 0, 5, 0.22f, Vec3(0.1f, 0.1f, 0.1f), false, 0.76f);
            f.cuerpos[m].soporte = mesa;
        }
    }
    mueble(T_ARCHIVADOR, modelos[M_ARCHIVADOR], 23.6f, 15.0f, mArch, -90, 45, 0.4f, metal, true);
    // Biblioteca: dos filas de estantes altos (riesgo de vuelco)
    for (float x : {1.8f, 2.7f, 3.6f}) {
        mueble(T_ESTANTE, modelos[M_ESTANTE], x, 2.2f, mEstante, 180, 60, 0.5f, madera, true);
        mueble(T_ESTANTE, modelos[M_ESTANTE], x, 4.6f, mEstante, 0, 60, 0.5f, madera, true);
    }
    mueble(T_MESA, modelos[M_MESA], 7.2f, 2.6f, mMesa, 0, 25, 0.35f, madera, false);
    mueble(T_MESA, modelos[M_MESA], 7.2f, 4.6f, mMesa, 0, 25, 0.35f, madera, false);
    // Oficina
    int escritorio = mueble(T_MESA, modelos[M_MESA], 13.0f, 2.6f, mMesa, 0, 30, 0.5f, madera, false);
    int mon = mueble(T_MONITOR, modelos[M_MONITOR], 13.0f, 2.5f, mMonitor, 0, 5, 0.22f, Vec3(0.1f, 0.1f, 0.1f), false, 0.76f);
    f.cuerpos[mon].soporte = escritorio;
    mueble(T_ARCHIVADOR, modelos[M_ARCHIVADOR], 15.6f, 1.0f, mArch, -90, 45, 0.4f, metal, true);
    mueble(T_ESTANTE, modelos[M_ESTANTE], 10.28f, 4.2f, mEstante, 90, 60, 0.5f, madera, true);
    // Hall
    mueble(T_MOSTRADOR, modelos[M_MOSTRADOR], 22.6f, 4.6f, mMostrador, 180, 80, 0.6f, Vec3(0.8f, 0.8f, 0.75f), false);
    mueble(T_BANCA, modelos[M_BANCA], 17.3f, 2.5f, mBanca, 90, 15, 0.35f, madera, false);
    mueble(T_MACETA, modelos[M_MACETA], 16.6f, 0.65f, mMaceta, 0, 20, 0.5f, Vec3(0.3f, 0.5f, 0.2f), true);
    mueble(T_MACETA, modelos[M_MACETA], 23.4f, 0.65f, mMaceta, 0, 20, 0.5f, Vec3(0.3f, 0.5f, 0.2f), true);
    mueble(T_MACETA, modelos[M_MACETA], 23.5f, 8.0f, mMaceta, 0, 20, 0.5f, Vec3(0.3f, 0.5f, 0.2f), true);

    // estado del evento
    for (auto& v : ventanas) v.rota = false;
    for (auto& l : lamparas) { l.ux = l.uz = l.vx = l.vz = 0; l.caida = false; l.encendida = true; l.fragil = false; }
    for (int k = 0; k < 3; ++k) lamparas[aleatorioEntero(0, (int)lamparas.size() - 1)].fragil = true;
    for (auto& z : zonas) z.ocupacion = 0;
    particulas.clear(); sonidos.clear(); idxBloqueo.clear();
    corteEnergia = false; bloqueoCreado = false; panelSobreJugador = false;
    escombrosCreados = 0; tProximoEscombro = 5.0f;
    bloqueo = aleatorioEntero(0, 1);
    bloqueoPos = Vec3(bloqueo == 0 ? 2.2f : 15.2f, 0, 8.0f);
}

void Escenario::prepararRender(Renderizador& r) {
    loteMuros   = r.crearLote(muros, true);
    lotePiso    = r.crearLote(piso);
    loteTecho   = r.crearLote(techo);
    loteExterior= r.crearLote(exterior);
    loteDecor   = r.crearLote(decoracion);
    loteCerco   = r.crearLote(cerco);
}

// ---------------------------------------------------------------------
//  Oscilador armónico forzado de un grado de libertad (Chopra, 2017):
//     m·u'' + c·u' + k·u = -m·a_g(t)  →  u'' + 2ζω·u' + ω²·u = -a_g(t)
//  Las luminarias colgantes son péndulos: ω = √(g/L).
// ---------------------------------------------------------------------
void Escenario::pasoFisico(float dt, const Vec3& aSuelo) {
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

// Colapso parcial del cielo raso/viga que bloquea el pasillo (activa CU-10)
void Escenario::crearBloqueo(MundoFisico& f) {
    float x = bloqueoPos.x;
    auto pieza = [&](int tipo, Vec3 p, Vec3 m, float masa, Vec3 col) {
        CuerpoRigido b;
        b.tipo = tipo; b.pos = p; b.mitad = m; b.masa = masa; b.mu = 0.8f; b.rest = 0.05f;
        b.color = col; b.dormido = false; b.apoyado = false;
        idxBloqueo.push_back(f.agregar(b));
    };
    pieza(T_VIGA, Vec3(x, 2.85f, 8.0f), Vec3(0.22f, 0.20f, 0.88f), 300, COLOR_CONCRETO);
    pieza(T_ESCOMBRO, Vec3(x - 0.65f, 2.6f, 7.6f), Vec3(0.30f, 0.22f, 0.30f), 70, COLOR_CONCRETO * 0.95f);
    pieza(T_ESCOMBRO, Vec3(x + 0.6f, 2.7f, 8.4f), Vec3(0.28f, 0.20f, 0.32f), 70, COLOR_CONCRETO * 1.05f);
    pieza(T_PLANCHA, Vec3(x + 0.1f, 3.1f, 8.0f), Vec3(0.55f, 0.02f, 0.62f), 8, Vec3(0.92f, 0.92f, 0.88f));
    polvoEn(Vec3(x, 1.5f, 8.0f), 120, 1.0f);
    sonidos.push_back({S_IMPACTO_FUERTE, 1.0f});
}

// Eventos del sismo: corte de energía, luminarias, ventanas, escombros y partículas
void Escenario::actualizar(float dt, float tSismo, bool sismoActivo, float intens, float aG, float pga,
                           MundoFisico& f, const Vec3& posJug, bool jugadorProtegido) {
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
                sonidos.push_back({S_LAMPARA, 0.8f});
            }
        }
        if (corteEnergia) for (auto& l : lamparas) l.encendida = false;
        // ventanas que se rompen cuando la aceleración real supera ~0.22 g
        for (auto& v : ventanas) {
            if (v.rota || aG < 0.22f) continue;
            if (aleatorio(0, 1) < dt * 2.5f * (aG - 0.22f)) {
                v.rota = true;
                sonidos.push_back({S_VIDRIO, 1.0f});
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
        // escombros aleatorios (nunca sobre zonas seguras)
        if (tSismo > tProximoEscombro && escombrosCreados < (int)(16.0f * pga + 0.5f) && intens > 0.3f) {
            tProximoEscombro = tSismo + aleatorio(1.0f, 2.2f);
            const Sala& s = salas[aleatorioEntero(0, (int)salas.size() - 1)];
            Vec3 p(aleatorio(s.area.min.x + 0.6f, s.area.max.x - 0.6f), 0, aleatorio(s.area.min.z + 0.6f, s.area.max.z - 0.6f));
            bool enZona = false;
            for (const auto& z : zonas) if (z.area.inflado(0.7f).contieneXZ(p)) enZona = true;
            if (!enZona) { soltarEscombro(f, p, aleatorio(0, 1) < 0.5f ? T_PLANCHA : T_ESCOMBRO); ++escombrosCreados; }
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
    // integración de partículas
    for (auto& q : particulas) {
        if (q.tipo == 2) {                   // vidrio: caída balística con rebote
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
            if (e.magnitud > 35) { sonidos.push_back({S_IMPACTO_FUERTE, limitar(e.magnitud / 120.0f, 0.3f, 1.0f)}); polvoEn(e.pos, 25, 0.4f); }
            else if (e.magnitud > 4) sonidos.push_back({S_IMPACTO, limitar(e.magnitud / 35.0f, 0.1f, 1.0f)});
        } else if (e.tipo == EF_VUELCO) {
            sonidos.push_back({S_IMPACTO_FUERTE, 1.0f});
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
                v.push_back({l.anclaje + Vec3(l.ux, -l.L - 0.12f, l.uz), Vec3(1.0f, 0.93f, 0.80f) * 0.95f});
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
    r.patron(P_CONCRETO); r.dibujarMalla(loteCerco);
    r.brillo(0.35f); r.patron(P_BALDOSA); r.dibujarMalla(lotePiso);
    r.brillo(0.08f); r.patron(P_MURO);    r.dibujarMalla(loteMuros);
    r.patron(P_NINGUNO); r.dibujarMalla(loteDecor);
    if (conTecho) r.dibujarMalla(loteTecho);

    // marcas de zonas seguras y punto de reunión
    r.patron(P_FRANJAS); r.emisivo(0.25f);
    for (const auto& z : zonas)
        r.dibujarCaja(AABB(Vec3(z.area.min.x, 0.0f, z.area.min.z), Vec3(z.area.max.x, 0.011f, z.area.max.z)), VERDE_SEGURIDAD);
    r.dibujarCaja(AABB(Vec3(puntoReunion.min.x, -0.01f, puntoReunion.min.z), Vec3(puntoReunion.max.x, 0.012f, puntoReunion.max.z)),
                  Vec3(0.1f, 0.65f, 0.3f));
    r.patron(P_NINGUNO);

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

    // carteles
    for (const auto& s : salidas) dibujarCartel(r, s.cartel, s.dirCartel, 0.9f, 0.32f, VERDE_SEGURIDAD);
    dibujarCartel(r, Vec3(7.0f, 2.75f, 8.0f), 0, 0.9f, 0.3f, VERDE_SEGURIDAD);
    dibujarCartel(r, Vec3(13.0f, 2.75f, 8.0f), 1, 0.9f, 0.3f, VERDE_SEGURIDAD);
    dibujarCartel(r, Vec3(20.0f, 2.75f, 5.6f), 2, 0.9f, 0.3f, VERDE_SEGURIDAD);
    for (const auto& z : zonas) dibujarCartel(r, z.cartel, z.dirCartel, 0.42f, 0.42f, VERDE_SEGURIDAD);
    // poste del punto de reunión
    r.dibujarCaja(AABB(Vec3(-4.45f, 0, -4.45f), Vec3(-4.35f, 2.2f, -4.35f)), Vec3(0.5f, 0.5f, 0.5f));
    dibujarCartel(r, Vec3(-4.4f, 2.35f, -4.3f), 2, 1.3f, 0.5f, VERDE_SEGURIDAD);
    dibujarCartel(r, Vec3(-4.3f, 2.35f, -4.4f), 0, 1.3f, 0.5f, VERDE_SEGURIDAD);

    // luminarias
    for (const auto& l : lamparas) {
        if (l.caida) continue;
        Vec3 p = l.anclaje + Vec3(l.ux, -l.L, l.uz);
        r.emisivo(l.encendida && !corteEnergia ? 1.1f : 0.0f);
        glPushMatrix();
        glTranslatef(p.x, p.y - 0.075f, p.z);
        glScalef(0.30f, 0.075f, 0.30f);
        if (modeloLampara >= 0) r.dibujarModelo(modeloLampara);
        else { glColor3f(0.9f, 0.9f, 0.9f); r.dibujarCubo(); }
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

    // árboles (cuádricas GLU)
    static GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    r.brillo(0.02f);
    for (const auto& a : arboles) {
        glPushMatrix();
        glTranslatef(a.p.x, 0, a.p.z);
        glRotatef(-90, 1, 0, 0);
        glColor3f(0.40f, 0.27f, 0.15f);
        gluCylinder(q, 0.18, 0.13, a.h, 10, 1);
        r.contar(20);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(a.p.x, a.h + 0.8f, a.p.z);
        glScalef(1.0f, 1.2f, 1.0f);
        glColor3f(0.18f, 0.42f, 0.16f);
        gluSphere(q, 1.3, 14, 10);
        r.contar(14 * 10 * 2);
        glPopMatrix();
    }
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
    textoTrazo("SALIDA A", Vec3(7.0f, 2.75f, 8.0f), 0, 0.15f, blanco);
    textoTrazo("SALIDA B", Vec3(13.0f, 2.75f, 8.0f), 1, 0.15f, blanco);
    textoTrazo("SALIDA B", Vec3(20.0f, 2.75f, 5.6f), 2, 0.15f, blanco);
    for (const auto& z : zonas) {
        textoTrazo("ZONA", z.cartel + Vec3(0, 0.07f, 0), z.dirCartel, 0.09f, blanco);
        textoTrazo("SEGURA", z.cartel + Vec3(0, -0.08f, 0), z.dirCartel, 0.075f, blanco);
    }
    textoTrazo("PUNTO DE", Vec3(-4.4f, 2.45f, -4.3f), 2, 0.15f, blanco);
    textoTrazo("REUNION", Vec3(-4.4f, 2.22f, -4.3f), 2, 0.15f, blanco);
    textoTrazo("PUNTO DE", Vec3(-4.3f, 2.45f, -4.4f), 0, 0.15f, blanco);
    textoTrazo("REUNION", Vec3(-4.3f, 2.22f, -4.4f), 0, 0.15f, blanco);
    // rótulos de ambientes sobre las puertas
    const Vec3 azul(0.12f, 0.18f, 0.35f);
    textoTrazo("AULA 101", Vec3(3.6f, 2.5f, 8.9f), 3, 0.14f, azul, 0.005f);
    textoTrazo("AULA 102", Vec3(11.6f, 2.5f, 8.9f), 3, 0.14f, azul, 0.005f);
    textoTrazo("LABORATORIO", Vec3(20.1f, 2.5f, 8.9f), 3, 0.14f, azul, 0.005f);
    textoTrazo("BIBLIOTECA", Vec3(7.8f, 2.5f, 7.1f), 2, 0.14f, azul, 0.005f);
    textoTrazo("OFICINA", Vec3(13.2f, 2.5f, 7.1f), 2, 0.14f, azul, 0.005f);
    // cables de las luminarias
    glColor3f(0.15f, 0.15f, 0.15f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    for (const auto& l : lamparas) {
        if (l.caida) continue;
        glVertex3f(l.anclaje.x, l.anclaje.y, l.anclaje.z);
        glVertex3f(l.anclaje.x + l.ux, l.anclaje.y - l.L, l.anclaje.z + l.uz);
    }
    glEnd();
    glLineWidth(1.0f);
}

void Escenario::dibujarParticulas() {
    if (particulas.empty()) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (int tipo = 0; tipo < 3; ++tipo) {
        glPointSize(tipo == 0 ? 2.5f : tipo == 1 ? 7.0f : 3.0f);
        glBegin(GL_POINTS);
        for (const auto& q : particulas) {
            if (q.tipo != tipo) continue;
            float a = limitar(q.vida / q.vidaMax, 0, 1) * (tipo == 1 ? 0.35f : 0.8f);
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
