// =====================================================================
//  PruebasColision.cpp — Pruebas reproducibles del motor físico
//  (Matriz de operacionalización: "Colisiones dinámicas" y HE6;
//   validación contra umbrales teóricos de la sección 8.3.3)
//
//  Ejecutar:  SimuladorSismo --test-colisiones
//  Salida:    consola + resultados/pruebas_colision.csv
// =====================================================================
#include "Fisica.h"
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <chrono>

struct ResultadoPrueba { std::string nombre; int vp = 0, fn = 0, fp = 0, vn = 0; float msPaso = 0; };

// Caídas a alta velocidad sobre una losa delgada (5 cm): ¿se detecta el contacto o hay efecto túnel?
static ResultadoPrueba pruebaTunelVertical(bool ccd) {
    ResultadoPrueba r;
    r.nombre = std::string("Caída sobre losa de 5 cm ") + (ccd ? "(con CCD)" : "(sin CCD)");
    fijarSemilla(7);
    double tiempo = 0; int pasos = 0;
    for (int k = 0; k < 200; ++k) {
        MundoFisico m;
        m.ccd = ccd;
        m.estaticos = {AABB(Vec3(-5, 1.0f, -5), Vec3(5, 1.05f, 5))};
        m.prepararEstaticos();
        CuerpoRigido b;
        float s = aleatorio(0.03f, 0.3f);
        b.mitad = Vec3(s, s, s);
        b.pos = Vec3(0, 1.05f + s + 0.4f, 0);
        b.vel = Vec3(0, -aleatorio(1.0f, 60.0f), 0);
        b.dormido = false; b.apoyado = false;
        m.agregar(b);
        for (int i = 0; i < 240; ++i) {
            auto t0 = std::chrono::high_resolution_clock::now();
            m.paso(Vec3());
            tiempo += std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            ++pasos;
        }
        if (m.cuerpos[0].pos.y > 1.04f) ++r.vp; else ++r.fn;
    }
    r.msPaso = (float)(tiempo / pasos);
    return r;
}

// Impactos laterales contra un muro de 20 cm a velocidades de hasta 80 m/s
static ResultadoPrueba pruebaTunelLateral(bool ccd) {
    ResultadoPrueba r;
    r.nombre = std::string("Impacto contra muro de 20 cm ") + (ccd ? "(con CCD)" : "(sin CCD)");
    fijarSemilla(11);
    for (int k = 0; k < 200; ++k) {
        MundoFisico m;
        m.ccd = ccd;
        m.estaticos = {AABB(Vec3(2.0f, 0, -5), Vec3(2.2f, 3, 5))};
        m.prepararEstaticos();
        CuerpoRigido b;
        float s = aleatorio(0.03f, 0.3f);
        b.mitad = Vec3(s, s, s);
        b.pos = Vec3(0, s + 0.2f, 0);
        b.vel = Vec3(aleatorio(1.0f, 80.0f), 0, 0);
        b.dormido = false; b.apoyado = false;
        m.agregar(b);
        for (int i = 0; i < 240; ++i) m.paso(Vec3());
        if (m.cuerpos[0].pos.x + s <= 2.0f + 1e-3f) ++r.vp; else ++r.fn;
    }
    return r;
}

// Casos positivos y negativos entre cuerpos dinámicos: pares que chocan (VP/FN)
// y pares que se desplazan en paralelo con holgura de 1–50 mm (FP/VN)
static ResultadoPrueba pruebaParesDinamicos() {
    ResultadoPrueba r;
    r.nombre = "Pares dinámicos (choque vs. holgura 1-50 mm)";
    fijarSemilla(23);
    for (int k = 0; k < 200; ++k) {
        bool debeChocar = (k % 2 == 0);
        MundoFisico m;
        m.prepararEstaticos();
        CuerpoRigido a, b;
        a.mitad = b.mitad = Vec3(0.2f, 0.2f, 0.2f);
        a.mu = b.mu = 0.0f;
        a.dormido = b.dormido = false;
        a.apoyado = b.apoyado = true;
        float hueco = aleatorio(0.001f, 0.05f);
        a.pos = Vec3(0, 0.2f, 0);
        if (debeChocar) {
            b.pos = Vec3(2.0f, 0.2f, 0);
            a.vel = Vec3(aleatorio(1, 8), 0, 0);
            b.vel = Vec3(-aleatorio(1, 8), 0, 0);
        } else {
            b.pos = Vec3(0.4f + hueco, 0.2f, 0);
            float v = aleatorio(1, 8);
            a.vel = b.vel = Vec3(0, 0, v);
        }
        m.agregar(a); m.agregar(b);
        int contactos = 0;
        for (int i = 0; i < 180; ++i) { m.paso(Vec3()); contactos += m.paresEstrechos; }
        bool detectado = contactos > 0;
        if (debeChocar) { if (detectado) ++r.vp; else ++r.fn; }
        else            { if (detectado) ++r.fp; else ++r.vn; }
    }
    return r;
}

int ejecutarPruebasColision() {
    std::printf("=====================================================================\n");
    std::printf(" PRUEBAS REPRODUCIBLES DEL MOTOR FÍSICO (paso fijo %.1f ms)\n", 1000.0f / 120.0f);
    std::printf("=====================================================================\n");
    std::vector<ResultadoPrueba> res = {pruebaTunelVertical(false), pruebaTunelVertical(true),
                                        pruebaTunelLateral(false), pruebaTunelLateral(true), pruebaParesDinamicos()};
    std::error_code ec;
    std::filesystem::create_directories("resultados", ec);
    std::ofstream csv("resultados/pruebas_colision.csv");
    csv << "prueba,VP,FN,FP,VN,sensibilidad_pct,tasa_falsos_positivos_pct\n";
    std::printf("\n%-48s %5s %5s %5s %5s %10s %8s\n", "Prueba", "VP", "FN", "FP", "VN", "Sensib.", "FP %");
    for (const auto& r : res) {
        float sens = (r.vp + r.fn) ? 100.0f * r.vp / (r.vp + r.fn) : 0;
        float tfp = (r.fp + r.vn) ? 100.0f * r.fp / (r.fp + r.vn) : 0;
        std::printf("%-48s %5d %5d %5d %5d %9.1f%% %7.1f%%\n", r.nombre.c_str(), r.vp, r.fn, r.fp, r.vn, sens, tfp);
        csv << "\"" << r.nombre << "\"," << r.vp << "," << r.fn << "," << r.fp << "," << r.vn << "," << sens << "," << tfp << "\n";
    }
    std::printf("Meta de la matriz: sensibilidad >= 95 %%, falsos positivos <= 5 %%\n");

    // ---------- Umbrales teóricos (8.3.3) ----------
    std::printf("\nUMBRAL DE DESLIZAMIENTO (a > mu*g), mu = 0.40, aceleración sostenida 2 s\n");
    csv << "\numbral,relacion,esperado,desplazamiento_m,resultado\n";
    for (float rel : {0.80f, 0.95f, 1.05f, 1.20f}) {
        MundoFisico m;
        m.prepararEstaticos();
        CuerpoRigido b;
        b.mitad = Vec3(0.4f, 0.1f, 0.4f);
        b.pos = Vec3(0, 0.1f, 0);
        b.mu = 0.4f; b.apoyado = true; b.dormido = false;
        m.agregar(b);
        float a = rel * 0.4f * GRAV;
        for (int i = 0; i < 240; ++i) m.paso(Vec3(-a, 0, 0));
        float d = std::fabs(m.cuerpos[0].pos.x);
        bool desliza = d > 0.005f, esperado = rel > 1.0f;
        std::printf("  a = %.2f*mu*g  -> desplazamiento %.3f m  (%s, esperado %s)  %s\n", rel, d,
                    desliza ? "desliza" : "no desliza", esperado ? "desliza" : "no desliza", desliza == esperado ? "OK" : "FALLA");
        csv << "deslizamiento," << rel << "," << (esperado ? "desliza" : "no_desliza") << "," << d << "," << (desliza == esperado ? "OK" : "FALLA") << "\n";
    }
    std::printf("\nUMBRAL DE BALANCEO/VUELCO (a/g > B/H), bloque B/H = 0.25, aceleración sostenida 3 s\n");
    for (float rel : {0.80f, 0.96f, 1.04f, 1.40f}) {
        MundoFisico m;
        m.prepararEstaticos();
        CuerpoRigido b;
        b.mitad = Vec3(0.25f, 1.0f, 0.25f);
        b.pos = Vec3(0, 1.0f, 0);
        b.mu = 0.9f; b.apoyado = true; b.dormido = false; b.puedeVolcar = true;
        m.agregar(b);
        float a = rel * 0.25f * GRAV;
        float maxTheta = 0;
        for (int i = 0; i < 360; ++i) { m.paso(Vec3(-a, 0, 0)); maxTheta = std::max(maxTheta, m.cuerpos[0].theta); }
        bool gira = maxTheta > 1e-3f, esperado = rel > 1.0f;
        std::printf("  a = %.2f*(B/H)*g -> giro máx %.1f°  %s (esperado %s)  %s\n", rel, maxTheta * 180 / PI_F,
                    m.cuerpos[0].volcado ? "VOLCÓ" : (gira ? "se balanceó" : "estable"), esperado ? "balanceo" : "estable",
                    gira == esperado ? "OK" : "FALLA");
        csv << "vuelco," << rel << "," << (esperado ? "balanceo" : "estable") << "," << maxTheta << "," << (gira == esperado ? "OK" : "FALLA") << "\n";
    }
    std::printf("\nResultados guardados en resultados/pruebas_colision.csv\n");
    return 0;
}
