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
    // Tipografía con suavizado (atlas de Aileron, CC0): si se carga, todo el texto del HUD
    // la usa; si no, quedan las fuentes bitmap de freeglut. ruta sin extensión.
    bool cargarFuente(const std::string& ruta);
    bool fuenteCargada();
    // texto en el plano XY del modelo actual (carteles 3D), centrado en el origen;
    // alto = altura de las mayúsculas en unidades del mundo
    void textoPlano(const std::string& s, float alto, const Vec3& color);
    // en pantallas táctiles se quitan de los textos las indicaciones de teclas: "agáchate [C]"
    extern bool sinTeclas;
    void inicio2D(int ancho, int alto);
    void fin2D();
    int  anchoTexto(const std::string& s, void* fuente);
    void texto(float x, float y, const std::string& s, void* fuente, const Vec3& color, float alfa = 1.0f);
    void textoCentrado(float cx, float y, const std::string& s, void* fuente, const Vec3& color, float alfa = 1.0f);
    void panel(float x, float y, float w, float h, const Vec3& color, float alfa);
    // Texto vectorial (fuente de trazos de freeglut) a cualquier tamaño, con trazo grueso,
    // sombra y tildes/eñe dibujadas a mano (la fuente solo trae ASCII). y = línea base.
    float anchoVector(const std::string& s, float alto);
    void textoVector(float cx, float y, const std::string& s, float alto, const Vec3& color,
                     float grosor = 3.0f, float alfa = 1.0f);
    void estrella(float cx, float cy, float radio, const Vec3& color, float alfa, bool rellena);
    void marco(float x, float y, float w, float h, const Vec3& color, float alfa, float grosor = 2.0f);
    // rectángulo sin borde con la opacidad variando de abajo (alfaAbajo) a arriba (alfaArriba)
    void degradado(float x, float y, float w, float h, const Vec3& color, float alfaAbajo, float alfaArriba);
    void barra(float x, float y, float w, float h, float valor, const Vec3& color);
    void minimapa(float x, float y, float w, float h, const Escenario& e, const MundoFisico& f,
                  const GestorAgentes& ag, const Jugador& j, const std::vector<Vec3>& ruta, bool mostrarRuta);
}
