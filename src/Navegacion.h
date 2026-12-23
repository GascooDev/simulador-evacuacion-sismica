// =====================================================================
//  Navegacion.h — Módulo 5: Navegación y agentes (8.1.4 y 8.4)
//  · Grilla de ocupación (equivalente discreto de una NavMesh) con
//    obstáculos estáticos y dinámicos (objetos caídos)
//  · Búsqueda A* (Hart et al., 1968) + suavizado por línea de vista
//  · Replanificación cuando un obstáculo invalida la ruta
//  · Campo de distancias (Dijkstra) al punto de reunión: rutas y retrocesos
//  · Agentes con máquina de estados: normal → reacción (detección) →
//    protección → espera → evacuación → a salvo; y repulsión tipo
//    fuerza social (Helbing y Molnár, 1995) entre personas
// =====================================================================
#pragma once
#include "Matematica.h"
#include "Fisica.h"
#include "Personajes.h"
#include <vector>
#include <string>

class Escenario;

class Navegacion {
public:
    float x0 = -24, z0 = -20, tam = 0.25f;
    int   W = 0, H = 0;
    std::vector<unsigned char> estatico, dinamico;
    std::vector<float> distReunion;
    std::vector<float> penal;          // costo extra de A* dentro de radios de caída (postes, árboles, fachada)
    void  penalizarPeligros(const Escenario& e, float costo = 3.0f);
    float msUltimaBusqueda = 0;
    int   busquedas = 0, replanificaciones = 0;

    void  construir(const std::vector<AABB>& solidos, float radio);
    bool  actualizarDinamico(const MundoFisico& f, float radio);      // true si cambió
    void  calcularCampo(const AABB& meta);
    bool  buscarCamino(const Vec3& desde, const Vec3& hasta, std::vector<Vec3>& camino);
    bool  caminoBloqueado(const std::vector<Vec3>& c, size_t desde) const;
    bool  lineaVista(const Vec3& a, const Vec3& b, bool soloEstatico = false) const;
    float penalEn(const Vec3& p) const;
    bool  atajoPeligroso(const Vec3& a, const Vec3& b) const;   // el atajo cruza un radio de caída
    float distancia(const Vec3& p) const;                               // m al punto de reunión
    Vec3  puntoLibre(const AABB& area) const;
    // centro de la celda más cercana a p con todas las vecinas (a "margen" celdas) libres:
    // un lugar donde una persona cabe de pie sin tocar sillas ni carpetas
    Vec3  puntoHolgado(const Vec3& p, int margen = 1) const;

    bool  dentro(int i, int j) const { return i >= 0 && j >= 0 && i < W && j < H; }
    bool  libre(int i, int j) const { return dentro(i, j) && !estatico[j * W + i] && !dinamico[j * W + i]; }
    bool  libreEstatico(int i, int j) const { return dentro(i, j) && !estatico[j * W + i]; }
    void  celda(const Vec3& p, int& i, int& j) const { i = (int)std::floor((p.x - x0) / tam); j = (int)std::floor((p.z - z0) / tam); }
    Vec3  centro(int i, int j) const { return Vec3(x0 + (i + 0.5f) * tam, 0, z0 + (j + 0.5f) * tam); }
private:
    bool  celdaLibreCercana(int& i, int& j) const;
};

enum EstadoAgente { AG_NORMAL, AG_REACCION, AG_PROTECCION, AG_PROTEGIDO, AG_ESPERA, AG_EVACUACION, AG_A_SALVO };
enum TipoAgente   { TA_PRUDENTE, TA_LENTO, TA_IMPULSIVO };

struct Agente {
    Vec3  pos, vel, meta;
    float yaw = 0;
    int   estado = AG_NORMAL, tipo = TA_PRUDENTE;
    float temporizador = 0;
    std::vector<Vec3> camino;
    size_t wp = 0;
    int   zona = -1;
    std::string sala;
    Vec3  colorRopa;                 // color del estado (minimapa)
    bool  agachado = false;
    float alturaVisual = 1.0f;
    int   modelo = -1;               // personaje 3D articulado (-1 = figura simple)
    PosePersona pose;
    Vec3  ultimaPos;
    float tAtascado = 0;
    bool  gesticula = false;         // solo el docente saluda (al inicio y en el punto de reunión)
    float tSaludo = 3.0f;            // cuenta regresiva para el próximo saludo
    bool  docente = false;           // decide la salida y la anuncia (y la cambia si se bloquea)
    bool  sigue = false;             // al salir del salón va detrás del usuario hasta estar afuera
    int   salida = -1;               // puerta elegida para evacuar
    float tDecidir = 0;              // próxima revisión de la ruta
    std::string nombre;
};

class GestorAgentes {
public:
    std::vector<Agente> agentes;
    Vec3 posJugador;                                 // para no ocupar la misma zona que el usuario
    const Personajes* personajes = nullptr;          // modelos 3D (si se cargaron)
    std::vector<std::string> avisos;                 // indicaciones del docente para el HUD (se vacían en Sesion)
    int  salidaDocente = -1;                         // puerta que indicó el docente
    void crear(const Escenario& esc, Navegacion& nav);
    void alerta();                                   // inicio de la alerta sísmica
    void finSismo();                                 // termina el movimiento fuerte
    void actualizar(float dt, float intensidad, const Escenario& esc, Navegacion& nav,
                    const MundoFisico& f, bool navCambio, std::vector<int>& ocupacion);
    void dibujar(Renderizador& r) const;
    int  aSalvo() const;
    static void dibujarPersona(Renderizador& r, const Vec3& pos, float yaw, const Vec3& ropa, float altura);
private:
    void planificar(Agente& a, Navegacion& nav, const Vec3& meta);
    void iniciarProteccion(Agente& a, const Escenario& esc, Navegacion& nav, std::vector<int>& ocupacion);
    void iniciarEvacuacion(Agente& a, const Escenario& esc, Navegacion& nav);
    // ruta al punto de reunión que cruza la salida k (vacía si esa puerta no es transitable)
    float rutaPorSalida(const Agente& a, const Escenario& esc, Navegacion& nav, int k, const Vec3& meta,
                        std::vector<Vec3>& camino) const;
    // evalúa las salidas y toma la mejor; devuelve la elegida (-1 si ninguna) y si hay otras bloqueadas
    int  decidirSalida(Agente& a, const Escenario& esc, Navegacion& nav, std::vector<int>* bloqueadas = nullptr);
};
