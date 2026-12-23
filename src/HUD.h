// =====================================================================
//  HUD.h — Interfaz 2D: texto con fuentes bitmap de freeglut, paneles,
//  barras y minimapa (GLU: gluOrtho2D)
// =====================================================================
#pragma once
#include "Matematica.h"
#include <string>
#include <vector>

class Escenario;
class MundoFisico;
class GestorAgentes;
class Jugador;

namespace HUD {
    extern void* FUENTE_GRANDE;
    extern void* FUENTE_NORMAL;
    extern void* FUENTE_PEQUENA;
    void inicio2D(int ancho, int alto);
    void fin2D();
    int  anchoTexto(const std::string& s, void* fuente);
    void texto(float x, float y, const std::string& s, void* fuente, const Vec3& color, float alfa = 1.0f);
    void textoCentrado(float cx, float y, const std::string& s, void* fuente, const Vec3& color, float alfa = 1.0f);
    void panel(float x, float y, float w, float h, const Vec3& color, float alfa);
    void barra(float x, float y, float w, float h, float valor, const Vec3& color);
    void minimapa(float x, float y, float w, float h, const Escenario& e, const MundoFisico& f,
                  const GestorAgentes& ag, const Jugador& j, const std::vector<Vec3>& ruta, bool mostrarRuta);
}
