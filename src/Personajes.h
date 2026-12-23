// =====================================================================
//  Personajes.h — Ocupantes 3D articulados (hombres y mujeres)
//  Modelos .obj generados por herramientas/generar_personajes.py y
//  cargados con Assimp. Cada personaje tiene 11 partes rígidas unidas
//  por articulaciones (cadera, rodilla, tobillo, hombro, codo) que se
//  animan con cinemática directa: caminar, correr y agacharse cubriéndose
//  la cabeza (protocolo "agáchate, cúbrete y sujétate").
// =====================================================================
#pragma once
#include "Matematica.h"
#include "Render.h"
#include "Animacion.h"
#include <memory>
#include <string>
#include <vector>

enum ParteCuerpo {
    PC_CUERPO, PC_BRAZO_I, PC_ANTEBRAZO_I, PC_BRAZO_D, PC_ANTEBRAZO_D,
    PC_MUSLO_I, PC_PIERNA_I, PC_PIE_I, PC_MUSLO_D, PC_PIERNA_D, PC_PIE_D,
    PC_FALDA,          // opcional: falda, vestido o faldón de bata (no se inclina con el tronco)
    PC_FALDA_AGACHADA, // opcional: la misma falda acomodada para la pose de protección
    PC_TOTAL
};

struct ModeloPersona {
    std::string nombre, descripcion;
    char  sexo = 'H';
    float altura = 1.7f;
    float caderaX = 0.085f, caderaY = 0.9f, rodillaY = 0.49f, tobilloY = 0.077f;
    float hombroX = 0.17f, hombroY = 1.4f, brazoL = 0.32f, abduccion = 8.0f;
    Malla partes[PC_TOTAL];
    int   triangulos = 0;
    int   animado = -1;     // índice en Personajes::animados (GLB con esqueleto) o -1
};

// Clips que usa un personaje con esqueleto (índices en su ModeloAnimado)
struct ClipsPersona {
    int reposo = -1, caminar = -1, correr = -1, saltar = -1;
    int sentadilla = -1, cubrirse = -1, caer = -1;
    float tSentadilla = 0, tCubrirse = 0;
};

// Estado de animación de una persona
struct PosePersona {
    float fase = 0;        // ciclo de marcha (rad)
    float marcha = 0;      // 0 quieto · 1 caminando · ~1.7 corriendo
    float agachado = 0;    // 0 de pie · 1 agachado cubriéndose
    float tiempo = 0;      // reloj propio (animación de reposo)
    float tSalto = -1;     // s desde el despegue (-1 = en el suelo)
    float tCaida = -1;     // s desde que perdió el equilibrio (-1 = de pie)
    void avanzar(float distancia, float velocidad, bool agachar, float dt);
};

class Personajes {
public:
    bool cargar(Renderizador& r, const std::string& carpeta);
    int  cantidad() const { return (int)modelos.size(); }
    int  buscar(const std::string& nombre) const;
    const ModeloPersona& modelo(int i) const { return modelos[i]; }
    // yaw en grados: 0 = mira hacia +z
    void dibujar(Renderizador& r, int id, const Vec3& pos, float yaw, const PosePersona& p) const;

private:
    std::vector<ModeloPersona> modelos;
    std::vector<std::unique_ptr<ModeloAnimado>> animados;
    std::vector<ClipsPersona> clipsAnimados;
    void cargarAnimados(Renderizador& r, const std::string& carpeta);
    void dibujarAnimado(Renderizador& r, const ModeloPersona& m, const Vec3& pos, float yaw, const PosePersona& p) const;
};
