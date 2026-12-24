// =====================================================================
//  PruebasMuros.cpp — Nadie atraviesa los muros del salón.
//
//  Desde una grilla de puntos dentro del salón se lanza a una persona
//  corriendo (3,4 m/s) en 72 direcciones, con fotogramas de 0,1 s (el peor
//  caso que admite el bucle principal) y los mismos subpasos y colisiones
//  que usan el usuario y los ocupantes. Una persona solo puede salir del
//  salón por el vano de una puerta abierta: nunca a través de un muro, una
//  ventana, una hoja de puerta ni el bloqueo de la otra puerta.
//  Se repite con cada puerta bloqueada. Además se prueba el cuerpo completo: de
//  pie y agachado (cubriéndose, con la cabeza adelantada), pegado a muros y
//  ventanas y mirando en 16 direcciones, ni la cabeza ni los hombros quedan
//  dentro de un sólido.
//
//  Ejecutar:  SimuladorSismo --test-muros
// =====================================================================
#include "Escenario.h"
#include "Fisica.h"
#include <cmath>
#include <cstdio>

namespace {
struct Perfil { const char* nombre; float radio, alto, pasoMax; };

// Avanza una persona como Jugador::actualizar / GestorAgentes: subpasos de ≤ 8 cm
void mover(const MundoFisico& f, Vec3& p, const Vec3& mov, const Perfil& q) {
    const int sub = std::max(1, (int)std::ceil(longitudXZ(mov) / 0.08f));
    for (int k = 0; k < sub; ++k) {
        p += mov * (1.0f / sub);
        f.colisionCirculo(p, q.radio, q.alto, 0.0f, q.pasoMax);
    }
}
}

// ¿el círculo (q, r) entre las alturas y0..y0+h toca algún sólido para personas?
bool solapa(const MundoFisico& f, const Vec3& q, float r, float y0, float h) {
    auto toca = [&](const AABB& s) {
        if (s.max.y < y0 + 0.2f || s.min.y > y0 + h) return false;
        float cx = limitar(q.x, s.min.x, s.max.x), cz = limitar(q.z, s.min.z, s.max.z);
        return (q.x - cx) * (q.x - cx) + (q.z - cz) * (q.z - cz) < (r - 0.01f) * (r - 0.01f);
    };
    for (const AABB& s : f.estaticos) if (toca(s)) return true;
    for (const AABB& s : f.obstaculosPersonas) if (toca(s)) return true;
    return false;
}

int pruebaCuerpo(const MundoFisico& f, const AABB& sala) {
    int fallos = 0, casos = 0;
    for (int agachado = 0; agachado < 2; ++agachado)
        for (float x0 = sala.min.x + 0.15f; x0 < sala.max.x; x0 += 0.35f)
            for (float z0 = sala.min.z + 0.15f; z0 < sala.max.z; z0 += 0.35f) {
                // solo junto a las paredes (a menos de 0,7 m), donde se arriesga a atravesarlas
                float borde = std::min(std::min(x0 - sala.min.x, sala.max.x - x0), std::min(z0 - sala.min.z, sala.max.z - z0));
                if (borde > 0.7f) continue;
                for (int k = 0; k < 16; ++k) {
                    float y = k * 6.2831853f / 16;
                    Vec3 fr(std::sin(y), 0, std::cos(y)), lat(-fr.z, 0, fr.x), p(x0, 0, z0);
                    const float alto = agachado ? 0.95f : 1.7f, cabeza = agachado ? 0.38f : 0.12f;
                    f.colisionCirculo(p, 0.22f, alto, 0.0f, TREPABLE);
                    f.contenerCuerpo(p, fr, alto, cabeza, true, 0.22f, TREPABLE);
                    f.colisionCirculo(p, 0.22f, alto, 0.0f, TREPABLE);
                    ++casos;
                    const float y0 = alto * 0.4f, h = alto * 0.6f;
                    bool mal = solapa(f, p + fr * cabeza, 0.16f, y0, h) || solapa(f, p + lat * 0.15f, 0.15f, y0, h) ||
                               solapa(f, p - lat * 0.15f, 0.15f, y0, h);
                    if (mal && ++fallos <= 5)
                        std::printf("  FALLO cuerpo %s en (%.2f, %.2f) mirando %.0f°\n", agachado ? "agachado" : "de pie", p.x, p.z, y * 57.3f);
                }
            }
    std::printf("Cuerpo completo junto a muros y ventanas: %d posturas, %d con cabeza u hombros dentro de un sólido\n", casos, fallos);
    return fallos;
}

// Cada poste cae en 36 direcciones: ningún tramo termina dentro de un muro, el techo,
// un tronco o un auto; los que caen hacia la escuela quedan recostados en ella.
int pruebaPostes(Escenario& esc, const MundoFisico& f) {
    int fallos = 0, caidas = 0, recostados = 0, contraEscuela = 0;
    auto penetra = [&](const Escenario::Poste& p) {
        const Vec3 eje = p.dir * std::sin(p.theta) + Vec3(0, std::cos(p.theta), 0);
        for (float s = 0.3f; s <= p.altura; s += 0.1f) {
            Vec3 c = p.base + eje * s;
            if (std::fabs(c.x) < esc.xAlero && c.z > esc.zAlero0 && c.z < esc.zAlero1 && c.y > esc.altura &&
                c.y < esc.yAlero + (esc.yCumbrera - esc.yAlero) * (1.0f - std::fabs(c.x) / esc.xAlero) - 0.02f) return true;
            for (const AABB& b : f.estaticos) {
                if (p.base.x >= b.min.x && p.base.x <= b.max.x && p.base.z >= b.min.z && p.base.z <= b.max.z) continue;
                if (c.x > b.min.x && c.x < b.max.x && c.z > b.min.z && c.z < b.max.z && c.y > b.min.y && c.y < b.max.y) return true;
            }
        }
        return false;
    };
    for (const auto& original : esc.postes)
        for (int k = 0; k < 36; ++k) {
            Escenario::Poste p = original;
            float a = k * 6.2831853f / 36;
            p.dir = Vec3(std::cos(a), 0, std::sin(a));
            p.theta = 0.06f; p.omega = 0.2f;
            Vec3 toque;
            bool choco = false;
            bool atraviesa = false;
            for (int t = 0; t < 1200 && p.theta < 1.5707f; ++t) {     // se revisa en cada paso de la caída
                if (esc.avanzarCaida(p, 1.0f / 120, f, &toque)) { choco = true; break; }
                if (penetra(p)) atraviesa = true;
            }
            ++caidas;
            if (choco) {
                ++recostados;
                if (esc.edificio.inflado(1.0f).contieneXZ(toque)) ++contraEscuela;
            }
            if (atraviesa && ++fallos <= 5)
                std::printf("  FALLO poste en (%.1f, %.1f) cayendo a %.0f°: atraviesa una estructura\n", p.base.x, p.base.z, a * 57.3f);
        }
    std::printf("Postes: %d caídas simuladas, %d recostadas en una estructura (%d contra la escuela), %d atraviesan algo\n",
                caidas, recostados, contraEscuela, fallos);
    return fallos;
}

// El puente del parque se cruza de punta a punta: una persona camina por el tablero
// (con la física del juego: subpasos, colisión y subir escalones) en ambos sentidos.
int pruebaPuente() {
    Escenario esc;
    if (!esc.cargarSueloParque("assets/escenario")) { std::printf("Puente: sin assets/escenario (prueba omitida)\n"); return 0; }
    MundoFisico f;
    f.terreno = &esc.terreno;
    f.obstaculosPersonas = esc.obstaculosParque;
    // tablero: la franja de celdas transitables más altas rodeadas de agua
    const MapaAlturas& t = esc.terreno;
    float mejor = -1; int ci = -1, cj = -1;
    for (int j = 2; j < t.H - 2; ++j)
        for (int i = 2; i < t.W - 2; ++i) {
            int k = j * t.W + i;
            if (t.tipo[k] || t.h[k] < 0.25f || t.h[k] > 0.6f) continue;
            if (t.tipo[k - 2] == 1 || t.tipo[k + 2] == 1 || t.tipo[k - 3] == 1 || t.tipo[k + 3] == 1) {
                if (t.h[k] > mejor) { mejor = t.h[k]; ci = i; cj = j; }
            }
        }
    if (ci < 0) { std::printf("Puente: no se encontró el tablero\n"); return 1; }
    const Vec3 centro(t.x0 + (ci + 0.5f) * t.tam, 0, t.z0 + (cj + 0.5f) * t.tam);
    // el puente va de orilla a orilla en z (agua a los lados en x)
    int fallos = 0;
    for (float sentido : {1.0f, -1.0f}) {
        Vec3 p = centro + Vec3(0, 0, -sentido * 3.5f);
        p.y = t.altura(p.x, p.z);
        const float meta = centro.z + sentido * 3.5f;
        for (int paso = 0; paso < 600 && (sentido > 0 ? p.z < meta : p.z > meta); ++paso) {
            Vec3 mov(0, 0, sentido * 1.5f / 60.0f);
            const int sub = std::max(1, (int)std::ceil(longitudXZ(mov) / 0.08f));
            for (int k = 0; k < sub; ++k) { p += mov * (1.0f / sub); f.colisionCirculo(p, 0.30f, 1.72f, p.y, 0.3f); }
            float suelo = f.alturaSuelo(p, 0.30f, p.y + 0.32f);
            if (suelo > p.y) p.y += std::min(suelo - p.y, 2.5f / 60.0f); else p.y = suelo;
        }
        bool cruzo = sentido > 0 ? p.z >= meta : p.z <= meta;
        if (!cruzo) { ++fallos; std::printf("  FALLO puente: se detuvo en z = %.2f (meta %.2f)\n", p.z, meta); }
    }
    // ...y no se sale por los costados: caminando contra la baranda, ni saltándola
    int fuera = 0;
    for (float lado : {1.0f, -1.0f})
        for (int salto = 0; salto < 2; ++salto) {
            Vec3 p = centro; p.y = t.altura(p.x, p.z);
            float vy = salto ? 3.4f : 0.0f;                         // mismo impulso que Jugador::saltar
            for (int paso = 0; paso < 240; ++paso) {
                Vec3 mov(lado * 1.5f / 60.0f, 0, 0);
                const int sub = std::max(1, (int)std::ceil(longitudXZ(mov) / 0.08f));
                for (int k = 0; k < sub; ++k) { p += mov * (1.0f / sub); f.colisionCirculo(p, 0.30f, 1.72f, p.y, 0.3f); }
                float suelo = f.alturaSuelo(p, 0.30f, p.y + 0.32f);
                if (vy != 0 || p.y > suelo + 0.01f) {               // en el aire: gravedad
                    vy -= 9.81f / 60.0f; p.y += vy / 60.0f;
                    if (p.y <= suelo && vy <= 0) { p.y = suelo; vy = 0; }
                } else if (suelo > p.y) p.y += std::min(suelo - p.y, 2.5f / 60.0f);
                else p.y = suelo;
            }
            if (std::fabs(p.x - centro.x) > 1.0f || p.y > centro.y + 0.7f) {
                ++fuera;
                std::printf("  FALLO puente: %s por el costado (x = %.2f, y = %.2f)\n", salto ? "saltó" : "salió", p.x, p.y);
            }
        }
    fallos += fuera;
    std::printf("Puente del parque (tablero en x = %.1f, z = %.1f): %s; barandas %s\n", centro.x, centro.z,
                fallos - fuera ? "NO se puede cruzar" : "se cruza en ambos sentidos", fuera ? "ATRAVESABLES" : "sólidas");
    return fallos;
}

// Antes del sismo las puertas están cerradas: nadie sale del salón (tampoco se entra);
// al empezar el movimiento se abren y quedan en el retenedor.
int pruebaPuertasCerradas() {
    const Perfil perfiles[] = {{"usuario", 0.30f, 1.72f, 0.30f}, {"ocupante", 0.22f, 1.70f, TREPABLE}};
    Escenario esc;
    MundoFisico f;
    AABB sala = esc.prepararPruebaMuros(f, 0);
    f.cuerpos.clear();                              // sin derrumbe: las dos puertas despejadas
    esc.cerrarPuertas(f);
    int fallos = 0, intentos = 0;
    for (const Perfil& q : perfiles)
        for (float pie : {0.0f, 0.6f})              // caminando y en lo más alto de un salto
            for (float x0 = sala.min.x + 0.8f; x0 < sala.max.x - 0.6f; x0 += 1.0f)
                for (float z0 = sala.min.z + 0.8f; z0 < sala.max.z - 0.6f; z0 += 1.0f)
                    for (int k = 0; k < 72; ++k) {
                        float a = k * 6.2831853f / 72;
                        Vec3 mov = Vec3(std::cos(a), 0, std::sin(a)) * 0.34f, p(x0, 0, z0);
                        ++intentos;
                        for (int t = 0; t < 60; ++t) {
                            const int sub = std::max(1, (int)std::ceil(longitudXZ(mov) / 0.08f));
                            for (int n = 0; n < sub; ++n) { p += mov * (1.0f / sub); f.colisionCirculo(p, q.radio, q.alto, pie, q.pasoMax); }
                        }
                        if (!sala.inflado(0.05f).contieneXZ(p) && ++fallos <= 5)
                            std::printf("  FALLO %s: salió en (%.2f, %.2f) con las puertas cerradas\n", q.nombre, p.x, p.z);
                    }
    esc.abrirPuertas();
    float t = 0;
    for (; esc.puertasAbriendo && t < 5.0f; t += 1.0f / 120) esc.moverPuertas(1.0f / 120, Vec3());
    if (esc.puertasAbriendo || esc.puertasCerradas) { ++fallos; std::printf("  FALLO: las puertas no se abrieron\n"); }
    std::printf("Puertas cerradas antes del sismo: %d recorridos, %d fallos; se abren en %.1f s\n", intentos, fallos, t);
    return fallos;
}

int ejecutarPruebasMuros() {
    const Perfil perfiles[] = {{"usuario", 0.30f, 1.72f, 0.30f}, {"ocupante", 0.22f, 1.70f, TREPABLE}};
    const float SZ0 = 19.5f, SX1 = 5.51f;
    int fallos = 0, salidas = 0, intentos = 0;
    for (int bloqueada = 0; bloqueada < 2; ++bloqueada) {
        Escenario esc;
        MundoFisico f;
        AABB sala = esc.prepararPruebaMuros(f, bloqueada);
        int porPuerta[2] = {0, 0};
        for (const Perfil& q : perfiles)
            for (float x0 = sala.min.x + 0.8f; x0 < sala.max.x - 0.6f; x0 += 1.0f)
                for (float z0 = sala.min.z + 0.8f; z0 < sala.max.z - 0.6f; z0 += 1.0f)
                    for (int k = 0; k < 72; ++k) {
                        float a = k * 6.2831853f / 72;
                        Vec3 dir(std::cos(a), 0, std::sin(a)), p(x0, 0, z0);
                        f.colisionCirculo(p, q.radio, q.alto, 0.0f, q.pasoMax);
                        ++intentos;
                        for (int t = 0; t < 120; ++t) {             // 12 s corriendo, con desvío lateral
                            Vec3 antes = p;
                            Vec3 lat(-dir.z, 0, dir.x);
                            mover(f, p, (dir + lat * (0.6f * std::sin(t * 0.7f + k))) * (3.4f * 0.1f), q);
                            bool dentroAntes = sala.contieneXZ(antes), dentroAhora = sala.contieneXZ(p);
                            if (dentroAntes && !dentroAhora) {
                                // ¿por dónde cruzó? debe ser el vano de la puerta abierta
                                bool porA = antes.z >= SZ0 && p.z < SZ0 && p.x > 1.2f && p.x < 2.8f;
                                bool porB = antes.x <= SX1 && p.x > SX1 && p.z > 27.4f && p.z < 29.0f;
                                bool ok = (porA && bloqueada != 0) || (porB && bloqueada != 1);
                                if (!ok) {
                                    if (++fallos <= 10)
                                        std::printf("  FALLO %s: cruzó el muro en (%.2f, %.2f) desde (%.2f, %.2f), puerta bloqueada %c\n",
                                                    q.nombre, p.x, p.z, x0, z0, bloqueada ? 'B' : 'A');
                                } else { ++salidas; ++porPuerta[porA ? 0 : 1]; }
                                break;
                            }
                        }
                    }
        std::printf("Puerta %c bloqueada: salidas por A = %d, por B = %d\n", bloqueada ? 'B' : 'A', porPuerta[0], porPuerta[1]);
        if (bloqueada == 0) { fallos += pruebaCuerpo(f, sala); fallos += pruebaPostes(esc, f); fallos += pruebaPuente(); }
    }
    fallos += pruebaPuertasCerradas();
    std::printf("Pruebas de muros: %d recorridos, %d salidas por la puerta abierta, %d fallos (cruces o cuerpo) -> %s\n",
                intentos, salidas, fallos, fallos == 0 ? "OK" : "FALLA");
    return fallos == 0 ? 0 : 1;
}
