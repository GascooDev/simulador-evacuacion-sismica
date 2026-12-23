// =====================================================================
//  Evaluacion.h — Módulo 6: Evaluación (CU-16 y CU-09)
//  Registra eventos con marca de tiempo, mide el desempeño del usuario
//  (VD1) y el rendimiento técnico (HE5/HE6), calcula un puntaje con
//  retroalimentación y exporta CSV para el análisis pretest/postest.
// =====================================================================
#pragma once
#include "Matematica.h"
#include <string>
#include <vector>
#include <set>

class Jugador;
class Escenario;
class MundoFisico;
class Navegacion;

enum Fase { F_MENU, F_EXPLORACION, F_ALERTA, F_SISMO, F_EVACUACION, F_RESULTADOS };

struct RegistroEvento { float t; std::string tipo, detalle; };
struct Medicion { float t, frameMs, fisicaMs; int triangulos, llamadas, cuerpos, despiertos; };

class Evaluador {
public:
    // marcas de tiempo (s desde el inicio de la sesión)
    float tAlerta = -1, tSismo = -1, tRespuesta = -1, tZona = -1, tFinSismo = -1,
          tInicioEvac = -1, tSalida = -1, tLlegada = -1, tFin = 0;
    float tFuerte = 0, tProtegido = 0, tRiesgo = 0, tAgachadoFuera = 0;
    int   errSalirSismo = 0, errRiesgo = 0, errCorrer = 0, golpes = 0, contactos = 0, retrocesos = 0;
    bool  vioBloqueo = false, completado = false, abandonado = false;
    bool  modoDemo = false;            // la sesión usó piloto automático (excluir del análisis)
    int   salidaUsada = -1;
    // dificultad, salto, equilibrio, salud y réplica
    std::string dificultad = "INTERMEDIO";
    int   saltos = 0, tropiezos = 0, descargas = 0;
    float salud = 100;
    bool  herido = false, pisoVidrios = false;
    float tReplicaFuerte = 0, tReplicaProtegido = 0;
    float tPeligroExterior = 0;        // s dentro del radio de caída de postes, árboles o fachadas al evacuar
    int   golpesPoste = 0;
    std::string justificacionReunion;
    float distancia = 0, distFinSismo = -1;
    std::set<int> zonasVistas, salidasVistas;
    int   totalZonas = 0, totalSalidas = 0;
    std::vector<RegistroEvento> eventos;
    std::vector<Medicion> rendimiento;

    // resultados
    float puntaje = 0, pProteccion = 0, pReaccion = 0, pEvacuacion = 0, pConducta = 0;
    std::string nivel, archivoEventos;
    std::vector<std::string> retro;
    float fpsMediana = 0, p95ms = 0, pctLentos = 0, p95fisica = 0;
    int   trisMax = 0, llamadasMax = 0;

    void reiniciar(int zonas, int salidas);
    void registrar(float t, const std::string& tipo, const std::string& detalle = "");
    void actualizar(float t, float dt, Fase fase, const Jugador& j, const Escenario& e,
                    const MundoFisico& f, const Navegacion& n, float intensidad);
    void reconocimiento(float t, const Jugador& j, const Escenario& e, const Navegacion& n);
    void golpe(float t, const std::string& que);
    void contacto(float t, const std::string& que);
    void medir(const Medicion& m) { if (rendimiento.size() < 400000) rendimiento.push_back(m); }
    void finalizar(float t, bool completo, unsigned semilla, float pga, int bloqueo, int replanes, int aSalvo, int agentes);
    float tiempoReaccion() const { return (tRespuesta >= 0 && tAlerta >= 0) ? tRespuesta - tAlerta : -1; }

private:
    bool  enRiesgoAntes = false, fueraAntes = false, corriendoAntes = false;
    float distMin = 1e9f, tUltimoContacto = -10, tUltimoGolpe = -10, dZonaAlerta = -1;
    void  estadisticasRendimiento();
    void  guardarCSV(unsigned semilla, float pga, int bloqueo, int replanes);
    static void podarResultados();     // conserva solo las últimas partidas (no acumula archivos)
};
