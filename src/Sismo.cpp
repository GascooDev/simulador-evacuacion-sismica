// =====================================================================
//  Sismo.cpp — Implementación del movimiento del suelo
// =====================================================================
#include "Sismo.h"
#include <fstream>
#include <sstream>
#include <cstdio>

// Envolvente trapezoidal-exponencial: crecimiento (ondas P), fase fuerte (ondas S)
// y decaimiento (ondas superficiales/coda).
float MovimientoSuelo::envolvente(float t) const {
    if (t < 0) return 0;
    if (t < t1) return (t / t1) * (t / t1);
    if (t < t2) return 1.0f;
    return std::exp(-c * (t - t2));
}

void MovimientoSuelo::generar(unsigned semilla, float pga_g, bool replica) {
    usaCSV = false;
    pgaG = pga_g;
    // la réplica es más corta: crecimiento rápido, fase fuerte breve y coda corta
    if (replica) { t1 = 1.0f; t2 = 4.5f; c = 0.65f; duracion = 12.0f; }
    else         { t1 = 3.0f; t2 = 13.0f; c = 0.38f; duracion = 26.0f; }
    std::mt19937 g(semilla);
    std::uniform_real_distribution<float> u01(0.f, 1.f);
    auto crear = [&](std::vector<Armonico>& v, int n, float fmin, float fmax, float peso) {
        v.clear();
        for (int i = 0; i < n; ++i) {
            // frecuencias log-uniformes; amplitud con espectro centrado en ~2 Hz
            float f = std::exp(std::log(fmin) + u01(g) * (std::log(fmax) - std::log(fmin)));
            float A = peso * f * std::exp(-f / 2.2f) * (0.6f + 0.8f * u01(g));
            v.push_back({A, 2.0f * PI_F * f, u01(g) * 2.0f * PI_F});
        }
    };
    crear(cx, 14, 0.6f, 7.0f, 1.0f);
    crear(cz, 14, 0.6f, 7.0f, 0.85f);
    crear(cy, 10, 2.5f, 12.0f, 0.30f);

    // Escalar para que el pico horizontal sea exactamente la PGA pedida
    escala = 1.0f;
    float pico = 0;
    for (float t = 0; t < duracion; t += 0.004f) pico = std::max(pico, longitudXZ(aceleracion(t)));
    escala = (pico > 0) ? pga_g * GRAV / pico : 1.0f;
    calcularDuracionSignificativa();
}

Vec3 MovimientoSuelo::aceleracion(float t) const {
    if (t < 0 || t > duracion) return Vec3();
    if (usaCSV) return muestraCSV(t);
    float e = envolvente(t);
    auto suma = [&](const std::vector<Armonico>& v) {
        float s = 0;
        for (const auto& a : v) s += a.A * std::sin(a.w * t + a.fase);
        return s;
    };
    return Vec3(suma(cx), suma(cy), suma(cz)) * (e * escala);
}

Vec3 MovimientoSuelo::desplazamiento(float t) const {
    if (t < 0 || t > duracion) return Vec3();
    if (usaCSV) {   // aproximación: u ≈ -a/ω² con ω de 1.5 Hz (solo para el efecto visual)
        float w = 2.0f * PI_F * 1.5f;
        return muestraCSV(t) * (-1.0f / (w * w));
    }
    float e = envolvente(t);
    auto suma = [&](const std::vector<Armonico>& v) {
        float s = 0;      // integral doble analítica de A·sin(wt+φ) → -A/w²·sin(wt+φ)
        for (const auto& a : v) s += -a.A / (a.w * a.w) * std::sin(a.w * t + a.fase);
        return s;
    };
    return Vec3(suma(cx), suma(cy), suma(cz)) * (e * escala);
}

float MovimientoSuelo::intensidad(float t) const {
    if (t < 0 || t > duracion) return 0;
    if (usaCSV) {
        int i = (int)(t / dtCSV);
        if (i < 0 || i >= (int)envCSV.size()) return 0;
        return envCSV[i];
    }
    return envolvente(t);
}

// Duración significativa por intensidad de Arias (Husid): tiempo entre el 5 % y 95 %
void MovimientoSuelo::calcularDuracionSignificativa() {
    std::vector<float> acum;
    float suma = 0, paso = 0.01f;
    for (float t = 0; t < duracion; t += paso) {
        Vec3 a = aceleracion(t);
        suma += (a.x * a.x + a.z * a.z) * paso;
        acum.push_back(suma);
    }
    if (suma <= 0) return;
    t05 = 0; t95 = duracion;
    for (size_t i = 0; i < acum.size(); ++i) if (acum[i] >= 0.05f * suma) { t05 = i * paso; break; }
    for (size_t i = 0; i < acum.size(); ++i) if (acum[i] >= 0.95f * suma) { t95 = i * paso; break; }
}

Vec3 MovimientoSuelo::muestraCSV(float t) const {
    float f = t / dtCSV;
    int i = (int)f;
    if (i < 0 || i + 1 >= (int)ax.size()) return Vec3();
    float k = f - i;
    return Vec3(mezclar(ax[i], ax[i + 1], k), mezclar(ay[i], ay[i + 1], k), mezclar(az[i], az[i + 1], k)) * escala;
}

bool MovimientoSuelo::cargarCSV(const std::string& ruta, float pga_g) {
    std::ifstream f(ruta);
    if (!f) { std::printf("[Sismo] No se pudo abrir el acelerograma '%s'\n", ruta.c_str()); return false; }
    std::vector<float> tt, xx, yy, zz;
    std::string linea;
    while (std::getline(f, linea)) {
        for (char& ch : linea) if (ch == ';' || ch == ',' || ch == '\t') ch = ' ';
        std::istringstream ss(linea);
        float t, a, b, cc = 0;
        if (!(ss >> t >> a >> b)) continue;   // salta cabeceras
        if (!(ss >> cc)) cc = 0;
        tt.push_back(t); xx.push_back(a * GRAV); zz.push_back(b * GRAV); yy.push_back(cc * GRAV);
    }
    if (tt.size() < 10) { std::printf("[Sismo] Acelerograma con muy pocas muestras\n"); return false; }
    dtCSV = (tt.back() - tt.front()) / (tt.size() - 1);
    ax = xx; ay = yy; az = zz;
    duracion = tt.back() - tt.front();
    usaCSV = true;
    escala = 1.0f;
    float pico = 0;
    for (size_t i = 0; i < ax.size(); ++i) pico = std::max(pico, std::sqrt(ax[i] * ax[i] + az[i] * az[i]));
    if (pga_g > 0 && pico > 0) escala = pga_g * GRAV / pico;
    pgaG = pico * escala / GRAV;
    // envolvente: máximo móvil de |a| en ±0.5 s normalizado
    envCSV.assign(ax.size(), 0);
    int ventana = std::max(1, (int)(0.5f / dtCSV));
    for (int i = 0; i < (int)ax.size(); ++i) {
        float m = 0;
        for (int j = std::max(0, i - ventana); j < std::min((int)ax.size(), i + ventana); ++j)
            m = std::max(m, std::sqrt(ax[j] * ax[j] + az[j] * az[j]));
        envCSV[i] = pico > 0 ? m / pico : 0;
    }
    calcularDuracionSignificativa();
    std::printf("[Sismo] Acelerograma cargado desde CSV: %zu muestras, dt=%.4f s, PGA=%.2f g, D5-95=%.1f s\n",
                ax.size(), dtCSV, pgaG, t95 - t05);
    return true;
}
