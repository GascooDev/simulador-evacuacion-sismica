// =====================================================================
//  Sismo.h — Excitación sísmica: aceleración del suelo a_g(t)
//  (Marco teórico 8.1.1 y 8.3.3). Genera un acelerograma sintético
//  (suma de armónicos con envolvente tipo Saragoni-Hart/Amin-Ang) o
//  carga un acelerograma real desde CSV:   t , ax(g) , az(g) [, ay(g)]
// =====================================================================
#pragma once
#include "Matematica.h"
#include <vector>
#include <string>

class MovimientoSuelo {
public:
    // Genera el registro sintético y lo escala para que su PGA sea pga_g·g
    // replica = true genera un evento corto (réplica durante la evacuación)
    void generar(unsigned semilla, float pga_g, bool replica = false);
    // Carga un acelerograma real; si pga_g > 0 lo reescala a esa PGA
    bool cargarCSV(const std::string& ruta, float pga_g);

    Vec3  aceleracion(float t) const;     // m/s²  (x,z horizontales; y vertical)
    Vec3  desplazamiento(float t) const;  // m     (para el temblor visual de la escena)
    float intensidad(float t) const;      // 0..1  (envolvente normalizada)
    bool  movimientoFuerteTerminado(float t) const { return t > t95 && intensidad(t) < 0.12f; }
    bool  terminado(float t) const { return t > duracion; }

    float pga() const { return pgaG; }
    float duracionTotal() const { return duracion; }
    float inicioFuerte() const { return t05; }
    float finFuerte() const { return t95; }
    bool  esRegistroReal() const { return usaCSV; }

private:
    struct Armonico { float A, w, fase; };
    std::vector<Armonico> cx, cy, cz;
    float escala = 1.0f, pgaG = 0.35f;
    float t1 = 3.0f, t2 = 13.0f, c = 0.38f, duracion = 26.0f;  // envolvente
    float t05 = 3.0f, t95 = 16.0f;                              // duración significativa (Arias 5–95 %)
    float envolvente(float t) const;
    void  calcularDuracionSignificativa();

    bool usaCSV = false;
    float dtCSV = 0.01f;
    std::vector<float> ax, ay, az, envCSV;
    Vec3 muestraCSV(float t) const;
};
