// =====================================================================
//  PruebasMuros.cpp — Nadie atraviesa los muros del salón.
//
//  Desde una grilla de puntos dentro del salón se lanza a una persona
//  corriendo (3,4 m/s) en 72 direcciones, con fotogramas de 0,1 s (el peor
//  caso que admite el bucle principal) y los mismos subpasos y colisiones
//  que usan el usuario y los ocupantes. Una persona solo puede salir del
//  salón por el vano de una puerta abierta: nunca a través de un muro, una
//  reja de ventana, una hoja de puerta ni el bloqueo de la otra puerta.
//  Se repite con cada puerta bloqueada.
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
    }
    std::printf("Pruebas de muros: %d recorridos, %d salidas por la puerta abierta, %d cruces indebidos -> %s\n",
                intentos, salidas, fallos, fallos == 0 ? "OK" : "FALLA");
    return fallos == 0 ? 0 : 1;
}
