// =====================================================================
//  Personajes.h — Estudiantes, docentes y el usuario con esqueleto (GLB)
//  Los modelos (dos estudiantes, un docente y una docente, con variantes de color)
//  se preparan con herramientas/blender/rig_personaje.py: esqueleto de 19
//  huesos, pesos de piel y clips de reposo, caminar, correr, agacharse,
//  cubrirse, saltar y caer. Aquí se mezclan según el estado de cada persona.
// =====================================================================
#pragma once
#include "Matematica.h"
#include "Render.h"
#include "Animacion.h"
#include <memory>
#include <string>
#include <vector>

// Clips que usa un personaje (índices en su ModeloAnimado)
struct ClipsPersona {
    int reposo = -1, caminar = -1, correr = -1, saltar = -1;
    int sentadilla = -1, cubrirse = -1, caer = -1, saludar = -1;
    float tSentadilla = 0, tCubrirse = 0;
};

struct ModeloPersona {
    std::string nombre, descripcion, archivo;
    char  sexo = 'H';
    float altura = 1.7f;
    int   triangulos = 0;
    int   animado = -1;     // índice en Personajes::animados
};

// Estado de animación de una persona
struct PosePersona {
    float fase = 0;        // ciclo de marcha (rad)
    float marcha = 0;      // 0 quieto · 1 caminando · ~1.7 corriendo
    float agachado = 0;    // 0 de pie · 1 agachado cubriéndose
    float tiempo = 0;      // reloj propio (animación de reposo)
    float tSalto = -1;     // s desde el despegue (-1 = en el suelo)
    float tCaida = -1;     // s desde que perdió el equilibrio (-1 = de pie)
    float tGesto = -1;     // s desde que empezó el gesto de saludo (-1 = ninguno)
    int   clipLibre = -1;  // clip propio del modelo que se reproduce entero (animales)
    float escalaZancada = 1.0f;   // < 1 para pasos cortos (perros)
    float tClip = 0;
    void avanzar(float distancia, float velocidad, bool agachar, float dt);
};

class Personajes {
public:
    // carpeta con personajes3d.txt y los GLB
    bool cargar(Renderizador& r, const std::string& carpeta);
    int  cantidad() const { return (int)modelos.size(); }
    int  buscar(const std::string& nombre) const;
    const ModeloPersona& modelo(int i) const { return modelos[i]; }
    float duracionGesto(int id) const;          // 0 si el personaje no tiene gesto
    int   clipPorNombre(int id, const std::string& nombre) const;   // -1 si no existe
    float duracionClip(int id, int clip) const;
    // yaw en grados: 0 = mira hacia +z
    void dibujar(Renderizador& r, int id, const Vec3& pos, float yaw, const PosePersona& p) const;

private:
    std::vector<ModeloPersona> modelos;
    std::vector<std::unique_ptr<ModeloAnimado>> animados;
    std::vector<ClipsPersona> clips;
};
