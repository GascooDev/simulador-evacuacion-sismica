// =====================================================================
//  Navegacion.cpp — Grilla, A*, campo de distancias y agentes
// =====================================================================
#include "Navegacion.h"
#include "Escenario.h"
#include "Render.h"
#include <GL/glu.h>
#include <queue>
#include <chrono>
#include <limits>

static const float INF = std::numeric_limits<float>::infinity();

void Navegacion::construir(const std::vector<AABB>& solidos, float radio) {
    tam = 0.25f;
    W = (int)std::ceil(48.0f / tam);     // x ∈ [-24, 24]
    H = (int)std::ceil(56.0f / tam);     // z ∈ [-20, 36]
    estatico.assign(W * H, 0);
    dinamico.assign(W * H, 0);
    for (const AABB& s : solidos) {
        if (s.max.y < 0.2f || s.min.y > 1.7f) continue;     // dinteles: no bloquean el paso
        int i0, j0, i1, j1;
        celda(s.min - Vec3(radio, 0, radio), i0, j0);
        celda(s.max + Vec3(radio, 0, radio), i1, j1);
        for (int j = std::max(0, j0); j <= std::min(H - 1, j1); ++j)
            for (int i = std::max(0, i0); i <= std::min(W - 1, i1); ++i) {
                Vec3 c = centro(i, j);
                if (c.x > s.min.x - radio && c.x < s.max.x + radio && c.z > s.min.z - radio && c.z < s.max.z + radio)
                    estatico[j * W + i] = 1;
            }
    }
}

bool Navegacion::actualizarDinamico(const MundoFisico& f, float radio) {
    std::vector<unsigned char> nuevo(W * H, 0);
    for (const auto& b : f.cuerpos) {
        if (!b.activo) continue;
        AABB c = b.caja();
        // los montones bajos (≤ 0,65 m, aunque les caiga una plancha) se trepan o saltan y bajo una viga apoyada (> 0,95 m) se pasa agachado
        if (c.max.y < TREPABLE || c.min.y > 0.95f) continue;
        int i0, j0, i1, j1;
        celda(c.min - Vec3(radio, 0, radio), i0, j0);
        celda(c.max + Vec3(radio, 0, radio), i1, j1);
        for (int j = std::max(0, j0); j <= std::min(H - 1, j1); ++j)
            for (int i = std::max(0, i0); i <= std::min(W - 1, i1); ++i) {
                Vec3 p = centro(i, j);
                if (p.x > c.min.x - radio && p.x < c.max.x + radio && p.z > c.min.z - radio && p.z < c.max.z + radio)
                    nuevo[j * W + i] = 1;
            }
    }
    if (nuevo == dinamico) return false;
    dinamico.swap(nuevo);
    return true;
}

bool Navegacion::atajoPeligroso(const Vec3& a, const Vec3& b) const {
    if (penal.empty()) return false;
    float extremos = std::max(penalEn(a), penalEn(b));
    int n = (int)(distanciaXZ(a, b) / (tam * 0.5f)) + 1;
    for (int k = 1; k < n; ++k)
        if (penalEn(a + (b - a) * (k / (float)n)) > extremos) return true;
    return false;
}

float Navegacion::penalEn(const Vec3& p) const {
    int i, j; celda(p, i, j);
    return (!penal.empty() && dentro(i, j)) ? penal[j * W + i] : 0.0f;
}

// Marca las celdas exteriores dentro de un radio de caída: A* las evita si hay otra ruta
void Navegacion::penalizarPeligros(const Escenario& e, float costo) {
    penal.assign(W * H, 0.0f);
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i) {
            Vec3 c = centro(i, j);
            if (!e.dentroEdificio(c) && e.distanciaPeligro(c) < 0) penal[j * W + i] = costo;
        }
}

bool Navegacion::celdaLibreCercana(int& i, int& j) const {
    if (libre(i, j)) return true;
    for (int r = 1; r <= 10; ++r)
        for (int dj = -r; dj <= r; ++dj)
            for (int di = -r; di <= r; ++di) {
                if (std::abs(di) != r && std::abs(dj) != r) continue;
                if (libre(i + di, j + dj)) { i += di; j += dj; return true; }
            }
    return false;
}

bool Navegacion::lineaVista(const Vec3& a, const Vec3& b, bool soloEstatico) const {
    Vec3 d = b - a;
    d.y = 0;
    float L = longitudXZ(d);
    int n = std::max(1, (int)(L / (tam * 0.4f)));
    for (int k = 0; k <= n; ++k) {
        Vec3 p = a + d * ((float)k / n);
        int i, j;
        celda(p, i, j);
        if (soloEstatico ? !libreEstatico(i, j) : !libre(i, j)) return false;
    }
    return true;
}

// A* sobre la grilla (8 vecinos, sin cortar esquinas, heurística octil)
bool Navegacion::buscarCamino(const Vec3& desde, const Vec3& hasta, std::vector<Vec3>& camino) {
    auto t0 = std::chrono::high_resolution_clock::now();
    camino.clear();
    int si, sj, gi, gj;
    celda(desde, si, sj);
    celda(hasta, gi, gj);
    bool metaExacta = libre(gi, gj);
    if (!celdaLibreCercana(si, sj) || !celdaLibreCercana(gi, gj)) return false;
    const int N = W * H;
    std::vector<float> g(N, INF);
    std::vector<int> padre(N, -1);
    std::vector<unsigned char> cerrado(N, 0);
    typedef std::pair<float, int> Nodo;
    std::priority_queue<Nodo, std::vector<Nodo>, std::greater<Nodo>> abiertos;
    auto h = [&](int i, int j) {
        float dx = (float)std::abs(i - gi), dz = (float)std::abs(j - gj);
        return (dx + dz) + (1.41421f - 2.0f) * std::min(dx, dz);
    };
    int inicio = sj * W + si, meta = gj * W + gi;
    g[inicio] = 0;
    abiertos.push(Nodo(h(si, sj), inicio));
    const int DI[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int DJ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    bool hallado = false;
    while (!abiertos.empty()) {
        int u = abiertos.top().second;
        abiertos.pop();
        if (cerrado[u]) continue;
        cerrado[u] = 1;
        if (u == meta) { hallado = true; break; }
        int ui = u % W, uj = u / W;
        for (int k = 0; k < 8; ++k) {
            int vi = ui + DI[k], vj = uj + DJ[k];
            if (!libre(vi, vj)) continue;
            if (k >= 4 && (!libre(ui + DI[k], uj) || !libre(ui, uj + DJ[k]))) continue;  // no cortar esquinas
            int v = vj * W + vi;
            float costo = g[u] + (k < 4 ? 1.0f : 1.41421f) * (1.0f + (penal.empty() ? 0.0f : penal[v]));
            if (costo < g[v]) {
                g[v] = costo;
                padre[v] = u;
                abiertos.push(Nodo(costo + h(vi, vj), v));
            }
        }
    }
    if (hallado) {
        std::vector<Vec3> bruto;
        for (int c = meta; c != -1; c = padre[c]) bruto.push_back(centro(c % W, c / W));
        std::reverse(bruto.begin(), bruto.end());
        bruto.front() = Vec3(desde.x, 0, desde.z);
        if (metaExacta) bruto.back() = Vec3(hasta.x, 0, hasta.z);
        // suavizado por línea de vista ("string pulling")
        camino.push_back(bruto[0]);
        size_t i = 0;
        while (i + 1 < bruto.size()) {
            size_t j = i + 1;
            while (j + 1 < bruto.size() && lineaVista(bruto[i], bruto[j + 1]) && !atajoPeligroso(bruto[i], bruto[j + 1])) ++j;
            camino.push_back(bruto[j]);
            i = j;
        }
    }
    msUltimaBusqueda = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    ++busquedas;
    return hallado;
}

bool Navegacion::caminoBloqueado(const std::vector<Vec3>& c, size_t desde) const {
    size_t k0 = desde > 0 ? desde - 1 : 0;
    for (size_t k = k0; k + 1 < c.size(); ++k)
        if (!lineaVista(c[k], c[k + 1])) return true;
    return false;
}

// Dijkstra multifuente desde el punto de reunión
void Navegacion::calcularCampo(const AABB& meta) {
    const int N = W * H;
    distReunion.assign(N, INF);
    typedef std::pair<float, int> Nodo;
    std::priority_queue<Nodo, std::vector<Nodo>, std::greater<Nodo>> cola;
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
            if (libre(i, j) && meta.contieneXZ(centro(i, j))) { distReunion[j * W + i] = 0; cola.push(Nodo(0, j * W + i)); }
    const int DI[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int DJ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!cola.empty()) {
        Nodo n = cola.top(); cola.pop();
        int u = n.second;
        if (n.first > distReunion[u]) continue;
        int ui = u % W, uj = u / W;
        for (int k = 0; k < 8; ++k) {
            int vi = ui + DI[k], vj = uj + DJ[k];
            if (!libre(vi, vj)) continue;
            if (k >= 4 && (!libre(ui + DI[k], uj) || !libre(ui, uj + DJ[k]))) continue;
            float d = distReunion[u] + (k < 4 ? tam : tam * 1.41421f);
            int v = vj * W + vi;
            if (d < distReunion[v]) { distReunion[v] = d; cola.push(Nodo(d, v)); }
        }
    }
}

float Navegacion::distancia(const Vec3& p) const {
    if (distReunion.empty()) return INF;
    int i, j;
    celda(p, i, j);
    float mejor = INF;
    for (int dj = -2; dj <= 2; ++dj)
        for (int di = -2; di <= 2; ++di) {
            if (!dentro(i + di, j + dj)) continue;
            float d = distReunion[(j + dj) * W + i + di] + tam * 0.5f * (std::abs(di) + std::abs(dj));
            if (d < mejor) mejor = d;
        }
    return mejor;
}

Vec3 Navegacion::puntoHolgado(const Vec3& p, int margen) const {
    int ci, cj; celda(p, ci, cj);
    auto holgada = [&](int i, int j) {
        for (int dj = -margen; dj <= margen; ++dj)
            for (int di = -margen; di <= margen; ++di) if (!libre(i + di, j + dj)) return false;
        return true;
    };
    for (int r = 0; r <= 16; ++r)
        for (int dj = -r; dj <= r; ++dj)
            for (int di = -r; di <= r; ++di) {
                if (std::abs(di) != r && std::abs(dj) != r) continue;
                if (holgada(ci + di, cj + dj)) return centro(ci + di, cj + dj);
            }
    return Vec3(p.x, 0, p.z);
}

Vec3 Navegacion::puntoLibre(const AABB& area) const {
    for (int k = 0; k < 60; ++k) {
        Vec3 p(aleatorio(area.min.x, area.max.x), 0, aleatorio(area.min.z, area.max.z));
        int i, j;
        celda(p, i, j);
        if (libre(i, j)) return p;
    }
    Vec3 c = area.centro();
    return Vec3(c.x, 0, c.z);
}

// =====================================================================
//  Agentes (ocupantes virtuales con comportamientos diferenciados)
// =====================================================================
void GestorAgentes::crear(const Escenario& esc, Navegacion& nav) {
    agentes.clear();
    // cada ocupante tiene su propio personaje, acorde a la sala y a su perfil de conducta
    // el docente junto a la pizarra; el resto en las sillas (orden barajado por la semilla)
    struct Perfil { int tipo; const char* personaje; };
    // un ocupante por personaje (sin repetir modelos): el docente Jake y el estudiante Mateo
    const Perfil perfiles[] = {{TA_PRUDENTE, "jake"}, {TA_PRUDENTE, "estudiante"}};
    std::vector<Vec3> lugares = esc.iniciosAgentes;
    for (size_t k = lugares.size() > 1 ? lugares.size() - 1 : 0; k > 1; --k)
        std::swap(lugares[k], lugares[1 + aleatorioEntero(0, (int)k - 1)]);
    const int nPerfiles = (int)(sizeof(perfiles) / sizeof(perfiles[0]));
    for (int n = 0; n < nPerfiles && n < (int)lugares.size(); ++n) {
        const Perfil& i = perfiles[n];
        Agente a;
        // de pie en el pasillo junto a su silla (no encima de ella ni entre dos carpetas)
        a.pos = a.ultimaPos = nav.puntoHolgado(lugares[n], 1);
        a.tipo = i.tipo;
        a.modelo = personajes ? personajes->buscar(i.personaje) : -1;
        a.gesticula = a.docente = std::string(i.personaje) == "jake";   // el docente gesticula y decide la ruta
        a.sigue = std::string(i.personaje) == "estudiante";             // Mateo sigue al usuario al salir
        a.nombre = a.docente ? "Jake" : "Mateo";
        a.tSaludo = aleatorio(1.0f, 2.0f);
        a.estado = AG_NORMAL;
        a.temporizador = aleatorio(0.5f, 5.0f);
        a.yaw = aleatorio(0, 360);
        const Sala* s = esc.salaEn(a.pos);
        a.sala = s ? s->nombre : "";
        agentes.push_back(a);
    }
}

void GestorAgentes::alerta() {
    for (auto& a : agentes) {
        a.estado = AG_REACCION;
        a.camino.clear();
        // tiempo de pre-movimiento (reconocimiento + decisión), distinto por perfil
        a.temporizador = a.tipo == TA_IMPULSIVO ? aleatorio(0.3f, 0.8f)
                       : a.tipo == TA_LENTO     ? aleatorio(2.5f, 4.5f) : aleatorio(0.6f, 1.6f);
    }
}

void GestorAgentes::finSismo() {
    for (auto& a : agentes) {
        if (a.estado == AG_EVACUACION || a.estado == AG_A_SALVO) continue;
        a.estado = AG_ESPERA;
        a.temporizador = a.tipo == TA_LENTO ? aleatorio(3.0f, 6.0f) : aleatorio(1.0f, 3.0f);
    }
}

int GestorAgentes::aSalvo() const {
    int n = 0;
    for (const auto& a : agentes) if (a.estado == AG_A_SALVO) ++n;
    return n;
}

// Orientación para cubrirse: hacia donde hay más espacio libre (la cabeza y los brazos
// quedan lejos de muros, ventanas y muebles); a igualdad, la más parecida a la actual
static float yawEspacioLibre(const MundoFisico& f, const Vec3& p, float yawActual) {
    float mejor = yawActual, puntaje = -1e9f;
    for (int k = 0; k < 16; ++k) {
        float yaw = k * 22.5f, y = yaw * PI_F / 180.0f;
        Vec3 d(std::sin(y), 0, std::cos(y));
        int libre = 0;
        for (float s : {0.35f, 0.6f, 0.9f, 1.3f}) {
            Vec3 q = p + d * s;
            const Vec3 q0 = q;
            f.colisionCirculo(q, 0.18f, 0.6f, p.y + 0.4f, 0.0f);
            if (distanciaXZ(q, q0) > 1e-3f) break;
            ++libre;
        }
        float dif = std::fabs(std::fmod(yaw - yawActual + 540.0f, 360.0f) - 180.0f);
        float pt = libre * 10.0f - dif / 180.0f;
        if (pt > puntaje) { puntaje = pt; mejor = yaw; }
    }
    return mejor;
}

void GestorAgentes::planificar(Agente& a, Navegacion& nav, const Vec3& meta) {
    a.meta = meta;
    nav.buscarCamino(a.pos, meta, a.camino);
    a.wp = a.camino.size() > 1 ? 1 : a.camino.size();
    a.tAtascado = 0;
}

void GestorAgentes::iniciarProteccion(Agente& a, const Escenario& esc, Navegacion& nav, std::vector<int>& ocupacion) {
    const Sala* s = esc.salaEn(a.pos);
    std::string sala = s ? s->nombre : "";
    int mejor = -1;
    float dmin = 1e9f;
    for (int pasada = 0; pasada < 2 && mejor < 0; ++pasada)
        for (int z = 0; z < (int)esc.zonas.size(); ++z) {
            if (ocupacion[z] >= 4) continue;
            if (pasada == 0 && esc.zonas[z].sala != sala) continue;
            float d = distanciaXZ(a.pos, esc.zonas[z].area.centro());
            if (distanciaXZ(posJugador, esc.zonas[z].area.centro()) < 3.5f) d += 6.0f;   // el usuario va hacia esa zona
            if (d < dmin) { dmin = d; mejor = z; }
        }
    a.estado = AG_PROTECCION;
    if (mejor < 0) { a.estado = AG_PROTEGIDO; a.agachado = true; return; }
    a.zona = mejor;
    int k = ocupacion[mejor]++;
    Vec3 c = esc.zonas[mejor].area.centro();
    Vec3 hueco = c + Vec3((k & 1) ? 0.28f : -0.28f, 0, (k & 2) ? 0.28f : -0.28f);
    planificar(a, nav, Vec3(hueco.x, 0, hueco.z));
}

static float largoCamino(const std::vector<Vec3>& c) {
    float L = 0;
    for (size_t i = 1; i < c.size(); ++i) L += distanciaXZ(c[i - 1], c[i]);
    return L;
}

float GestorAgentes::rutaPorSalida(const Agente& a, const Escenario& esc, Navegacion& nav, int k, const Vec3& meta,
                                   std::vector<Vec3>& camino) const {
    camino.clear();
    std::vector<Vec3> c1, c2;
    const Salida& s = esc.salidas[k];
    if (!nav.buscarCamino(a.pos, s.exterior, c1)) return 1e9f;
    // la ruta debe salir por esta puerta (no rodear el salón saliendo por la otra)
    int primera = -1;
    for (size_t i = 1; i < c1.size() && primera < 0; ++i)
        for (int t = 0; t <= 10 && primera < 0; ++t) {
            int e = esc.salidaEn(c1[i - 1] + (c1[i] - c1[i - 1]) * (t / 10.0f));
            if (e >= 0) primera = e;
        }
    if (primera != k) return 1e9f;
    if (!nav.buscarCamino(s.exterior, meta, c2)) return 1e9f;
    camino = c1;
    camino.insert(camino.end(), c2.begin() + (c2.empty() ? 0 : 1), c2.end());
    return largoCamino(camino);
}

int GestorAgentes::decidirSalida(Agente& a, const Escenario& esc, Navegacion& nav, std::vector<int>* bloqueadas) {
    int mejor = -1;
    float cmin = 1e9f;
    std::vector<Vec3> c, elegido;
    for (int k = 0; k < (int)esc.salidas.size(); ++k) {
        float costo = rutaPorSalida(a, esc, nav, k, a.meta, c);
        if (costo >= 1e8f) { if (bloqueadas) bloqueadas->push_back(k); continue; }
        if (costo < cmin) { cmin = costo; mejor = k; elegido = c; }
    }
    if (mejor >= 0) { a.camino = elegido; a.wp = a.camino.size() > 1 ? 1 : a.camino.size(); a.tAtascado = 0; }
    return mejor;
}

void GestorAgentes::iniciarEvacuacion(Agente& a, const Escenario& esc, Navegacion& nav) {
    a.estado = AG_EVACUACION;
    a.agachado = false;
    a.tDecidir = 1.0f;
    AABB area(esc.puntoReunion.min + Vec3(0.6f, 0, 0.6f), esc.puntoReunion.max - Vec3(0.6f, 0, 0.6f));
    a.meta = nav.puntoLibre(area);
    if (!esc.dentroEdificio(a.pos)) { planificar(a, nav, a.meta); return; }
    std::vector<int> bloq;
    int k = decidirSalida(a, esc, nav, &bloq);
    if (k < 0) { planificar(a, nav, a.meta); return; }      // sin salida evaluable: ruta directa (se reintenta)
    a.salida = k;
    if (a.docente) {
        salidaDocente = k;
        std::string m = a.nombre + " (docente): ";
        if (!bloq.empty()) m += "¡La " + esc.salidas[bloq[0]].nombre + " está bloqueada! Salgan por la " + esc.salidas[k].nombre + ".";
        else m += "Salgan por la " + esc.salidas[k].nombre + ": es la ruta más corta y despejada.";
        avisos.push_back(m);
    }
}

void GestorAgentes::actualizar(float dt, float intens, const Escenario& esc, Navegacion& nav,
                               const MundoFisico& f, bool navCambio, std::vector<int>& ocupacion) {
    bool sismoTerminado = true;
    for (const auto& a : agentes) if (a.estado == AG_REACCION || a.estado == AG_PROTECCION || a.estado == AG_PROTEGIDO) sismoTerminado = false;

    for (size_t idx = 0; idx < agentes.size(); ++idx) {
        Agente& a = agentes[idx];
        bool llego = a.camino.empty() || a.wp >= a.camino.size();
        switch (a.estado) {
        case AG_NORMAL:
            if (llego && !a.gesticula) {          // el docente se queda frente a la pizarra
                a.temporizador -= dt;
                if (a.temporizador <= 0) {
                    const Sala* s = esc.salaEn(a.pos);
                    if (s) {
                        AABB ar(s->area.min + Vec3(0.6f, 0, 0.6f), s->area.max - Vec3(0.6f, 0, 0.6f));
                        planificar(a, nav, nav.puntoLibre(ar));
                    }
                    a.temporizador = aleatorio(3.0f, 9.0f);
                }
            }
            break;
        case AG_REACCION:
            a.temporizador -= dt;
            if (a.temporizador <= 0) {
                if (a.tipo == TA_IMPULSIVO) iniciarEvacuacion(a, esc, nav);   // conducta de riesgo
                else iniciarProteccion(a, esc, nav, ocupacion);
            }
            break;
        case AG_PROTECCION:
            if (llego) { a.estado = AG_PROTEGIDO; a.agachado = true; a.yaw = yawEspacioLibre(f, a.pos, a.yaw); }
            break;
        case AG_ESPERA:
            a.temporizador -= dt;
            if (a.temporizador <= 0) iniciarEvacuacion(a, esc, nav);
            break;
        case AG_EVACUACION: {
            if (esc.enPuntoReunion(a.pos) && (llego || distanciaXZ(a.pos, a.meta) < 0.8f)) {
                a.estado = AG_A_SALVO; a.camino.clear(); break;
            }
            a.tDecidir -= dt;
            const bool adentro = esc.dentroEdificio(a.pos);
            if (a.sigue && adentro) {
                // Mateo va detrás del usuario mientras sale del salón (a ~1,2 m, sin empujarlo)
                if (a.tDecidir <= 0) {
                    a.tDecidir = 0.4f;
                    Vec3 d = posJugador - a.pos; d.y = 0;
                    float dd = longitudXZ(d);
                    if (dd < 1.5f) a.camino.clear();
                    else {
                        Vec3 meta = posJugador - d * (1.1f / dd);
                        Vec3 guardada = a.meta;
                        planificar(a, nav, meta);
                        a.meta = guardada;
                    }
                }
                break;
            }
            if (a.sigue && !adentro) {                // ya afuera: sigue solo al punto de reunión
                a.sigue = false;
                planificar(a, nav, a.meta);
                break;
            }
            // sin ruta, al final de una ruta que no llegó o quieto mucho rato: decide de nuevo
            bool quieto = a.tAtascado > 2.5f;
            if (a.tDecidir <= 0 && (a.camino.empty() || llego || quieto)) {
                a.tDecidir = 1.0f;
                if (adentro) {
                    int antes = a.salida;
                    int k = decidirSalida(a, esc, nav);
                    if (k < 0) {                       // todo bloqueado por ahora: se aparta a un lugar libre
                        planificar(a, nav, nav.puntoHolgado(a.pos + Vec3(aleatorio(-1, 1), 0, aleatorio(-1, 1)), 1));
                    } else {
                        a.salida = k;
                        if (a.docente && antes >= 0 && k != antes) {
                            salidaDocente = k;
                            avisos.push_back(a.nombre + " (docente): ¡Cambio de ruta! La " + esc.salidas[antes].nombre +
                                             " quedó bloqueada, vamos por la " + esc.salidas[k].nombre + ".");
                        }
                    }
                } else {
                    Vec3 guardada = a.meta;
                    planificar(a, nav, guardada);
                }
            }
            break;
        }
        default: break;
        }

        // replanificación ante obstáculos dinámicos (CU-10 en agentes autónomos): en la
        // evacuación, dentro del salón, se vuelve a elegir la salida (el docente lo anuncia)
        if (navCambio && !a.camino.empty() && a.wp < a.camino.size() && nav.caminoBloqueado(a.camino, a.wp)) {
            if (a.estado == AG_EVACUACION && esc.dentroEdificio(a.pos) && !a.sigue) { a.camino.clear(); a.tDecidir = 0; }
            else planificar(a, nav, a.meta);
            ++nav.replanificaciones;
        }

        // velocidad deseada según estado y perfil
        float v0 = (a.estado == AG_NORMAL) ? 0.7f : 1.3f;
        if (a.sigue && a.estado == AG_EVACUACION && distanciaXZ(a.pos, posJugador) > 4.0f) v0 = 1.9f;   // alcanza al usuario
        if (a.tipo == TA_IMPULSIVO && a.estado == AG_EVACUACION && !sismoTerminado) v0 = 2.6f;
        if (a.tipo == TA_LENTO) v0 *= 0.8f;
        if (a.pose.tCaida >= 0) {                        // derribado (p. ej. por un poste): se levanta
            v0 = 0;
            if (a.pose.tCaida > 2.4f) a.pose.tCaida = -1;
        }
        v0 *= (1.0f - 0.5f * intens);                    // caminar durante el sismo es difícil

        Vec3 deseada;
        if (a.wp < a.camino.size()) {
            Vec3 d = a.camino[a.wp] - a.pos;
            d.y = 0;
            float dist = longitudXZ(d);
            if (dist < 0.3f) ++a.wp;
            else deseada = d * (v0 / dist);
        }
        // repulsión social entre personas: A·exp((r - d)/B)
        Vec3 rep;
        {   // el usuario también ejerce repulsión
            Vec3 d = a.pos - posJugador;
            d.y = 0;
            float dd = longitudXZ(d);
            if (dd < 1.2f && dd > 1e-3f) rep += d * (2.5f * std::exp((0.55f - dd) / 0.2f) / dd);
        }
        for (size_t k = 0; k < agentes.size(); ++k) {
            if (k == idx) continue;
            Vec3 d = a.pos - agentes[k].pos;
            d.y = 0;
            float dd = longitudXZ(d);
            if (dd < 1.0f && dd > 1e-3f) rep += d * (1.5f * std::exp((0.45f - dd) / 0.2f) / dd);
        }
        if (a.estado == AG_PROTEGIDO || a.estado == AG_A_SALVO) rep = rep * 0.3f;
        Vec3 objetivo = deseada + rep;
        a.vel += (objetivo - a.vel) * std::min(1.0f, dt / 0.25f);   // tiempo de relajación τ = 0.25 s
        // trepar escombros bajos (más lento) y agacharse bajo una viga caída
        bool bajoViga = false;
        for (const auto& b : f.cuerpos) {
            if (!b.activo || b.tipo != T_VIGA) continue;
            AABB c = b.caja();
            if (c.min.y > 0.9f && c.min.y < 1.7f && c.inflado(0.7f).contieneXZ(a.pos)) bajoViga = true;
        }
        if (a.estado == AG_EVACUACION || a.estado == AG_A_SALVO) a.agachado = bajoViga;
        if (a.pos.y > 0.05f) a.vel = a.vel * 0.85f;
        Vec3 antes = a.pos;
        float pie = a.pos.y;
        {   // subpasos de ≤ 8 cm: nadie atraviesa muros aunque el fotograma sea largo
            Vec3 mov = a.vel * dt; mov.y = 0;
            const int sub = std::max(1, (int)std::ceil(longitudXZ(mov) / 0.08f));
            for (int k = 0; k < sub; ++k) {
                a.pos += mov * (1.0f / sub);
                f.colisionCirculo(a.pos, 0.22f, a.agachado ? 0.95f : 1.7f, pie, TREPABLE);
            }
            // hombros, brazos y cabeza (adelantada al cubrirse) fuera de muros y muebles
            const float ya = a.yaw * PI_F / 180.0f, alto = a.agachado ? 0.95f : 1.7f;
            f.contenerCuerpo(a.pos, Vec3(std::sin(ya), 0, std::cos(ya)), alto, a.agachado ? 0.38f : 0.12f, true, 0.22f, TREPABLE);
            f.colisionCirculo(a.pos, 0.22f, alto, pie, TREPABLE);
        }
        float suelo = f.alturaSuelo(a.pos, 0.22f, pie + TREPABLE);
        a.pos.y = pie + (suelo - pie) * std::min(1.0f, dt * 6.0f);
        float recorrido = distanciaXZ(a.pos, antes);
        a.pose.avanzar(recorrido, dt > 0 ? recorrido / dt : 0.0f, a.agachado, dt);
        if (longitudXZ(a.vel) > 0.1f && a.estado != AG_PROTEGIDO) a.yaw = std::atan2(a.vel.x, a.vel.z) * 180.0f / PI_F;

        // gesto del docente: saluda a la clase al inicio y, ya a salvo, a quienes llegan
        if (a.gesticula && personajes) {
            float d = personajes->duracionGesto(a.modelo);
            bool enGesto = a.pose.tGesto >= 0 && a.pose.tGesto < d;
            if (!enGesto && d > 0 && (a.estado == AG_NORMAL || a.estado == AG_A_SALVO) && longitudXZ(a.vel) < 0.3f) {
                a.tSaludo -= dt;
                if (a.tSaludo <= 0) { a.pose.tGesto = 0; a.tSaludo = a.estado == AG_NORMAL ? 1e9f : aleatorio(5.0f, 9.0f); }
            }
            if (a.estado == AG_A_SALVO && a.tSaludo > 1e8f) a.tSaludo = 0.5f;     // al llegar, saluda de inmediato
            if (a.estado != AG_NORMAL && a.estado != AG_A_SALVO) a.pose.tGesto = -1;
        }

        // detección de atasco → replanificar
        if (a.wp < a.camino.size() || a.estado == AG_EVACUACION) {
            if (distanciaXZ(a.pos, a.ultimaPos) < 0.01f) a.tAtascado += dt; else a.tAtascado = 0;
            if (a.tAtascado > 2.0f && a.estado != AG_EVACUACION && a.wp < a.camino.size()) { planificar(a, nav, a.meta); ++nav.replanificaciones; }
        }
        a.ultimaPos = a.pos;
        float objetivoAlt = a.agachado ? 0.58f : 1.0f;
        a.alturaVisual += (objetivoAlt - a.alturaVisual) * std::min(1.0f, dt * 6.0f);

        // color de ropa = estado (leyenda en el minimapa)
        switch (a.estado) {
        case AG_NORMAL:     a.colorRopa = Vec3(0.30f, 0.45f, 0.80f); break;
        case AG_REACCION:   a.colorRopa = Vec3(0.95f, 0.80f, 0.20f); break;
        case AG_PROTECCION: a.colorRopa = Vec3(0.95f, 0.55f, 0.15f); break;
        case AG_PROTEGIDO:
        case AG_ESPERA:     a.colorRopa = Vec3(0.20f, 0.75f, 0.30f); break;
        case AG_EVACUACION: a.colorRopa = (a.tipo == TA_IMPULSIVO && !sismoTerminado) ? Vec3(0.85f, 0.15f, 0.15f) : Vec3(0.15f, 0.75f, 0.85f); break;
        default:            a.colorRopa = Vec3(0.92f, 0.92f, 0.92f); break;
        }
    }
}

void GestorAgentes::dibujarPersona(Renderizador& r, const Vec3& pos, float yaw, const Vec3& ropa, float altura) {
    static GLUquadric* q = gluNewQuadric();
    gluQuadricNormals(q, GLU_SMOOTH);
    glPushMatrix();
    glTranslatef(pos.x, 0, pos.z);
    glRotatef(yaw, 0, 1, 0);
    glScalef(1, altura, 1);
    glColor3f(0.15f, 0.18f, 0.30f);                       // piernas
    for (float x : {-0.09f, 0.09f}) {
        glPushMatrix(); glTranslatef(x, 0, 0); glRotatef(-90, 1, 0, 0);
        gluCylinder(q, 0.08, 0.07, 0.85, 8, 1); glPopMatrix();
    }
    glColor3f(ropa.x, ropa.y, ropa.z);                    // torso
    glPushMatrix(); glTranslatef(0, 0.85f, 0); glRotatef(-90, 1, 0, 0);
    gluCylinder(q, 0.20, 0.17, 0.60, 12, 1);
    glTranslatef(0, 0, 0.6f); gluDisk(q, 0, 0.17, 12, 1);
    glPopMatrix();
    for (float x : {-0.25f, 0.25f}) {                     // brazos
        glPushMatrix(); glTranslatef(x, 1.42f, 0); glRotatef(90, 1, 0, 0);
        gluCylinder(q, 0.06, 0.05, 0.55, 8, 1); glPopMatrix();
    }
    glColor3f(0.85f, 0.66f, 0.50f);                       // cabeza
    glPushMatrix(); glTranslatef(0, 1.62f, 0); gluSphere(q, 0.13, 12, 10); glPopMatrix();
    glPopMatrix();
    r.contar(2 * 16 + 24 + 12 + 2 * 16 + 240);
}

void GestorAgentes::dibujar(Renderizador& r) const {
    r.brillo(0.15f);
    for (const auto& a : agentes) {
        if (personajes && a.modelo >= 0) personajes->dibujar(r, a.modelo, a.pos, a.yaw, a.pose);
        else dibujarPersona(r, a.pos, a.yaw, a.colorRopa, a.alturaVisual);
    }
}
