// =====================================================================
//  Animacion.h — Personajes con esqueleto (skinning) y mezcla de clips
//  · Carga un GLB/glTF con malla, huesos y animaciones (Assimp)
//  · Clips adicionales desde otros archivos (se enlazan por nombre de hueso)
//  · Muestreo de claves: interpolación lineal (posición/escala) y SLERP
//    (rotación); mezcla ponderada de varios clips a la vez
//    (reposo ↔ caminar ↔ correr, agacharse, saltar)
//  · Skinning lineal por vértice (hasta 4 huesos) calculado en CPU
//  · El desplazamiento horizontal de la cadera ("root motion") se anula:
//    la posición la decide el simulador y el clip solo aporta la pose
// =====================================================================
#pragma once
#include "Matematica.h"
#include "Render.h"
#include <string>
#include <vector>

class ModeloAnimado {
public:
    // Una capa de la mezcla. t en segundos. mascara: 0 = todo el cuerpo,
    // 1 = solo cadera y piernas, 2 = solo tronco, brazos y cabeza.
    // sinVertical anula la subida/bajada de la cadera del clip (en el salto la
    // altura la pone la física).
    struct Capa { int clip; float t; float peso; int mascara = 0; bool sinVertical = false; };
    // SOBRE = todo el cuerpo, pero reemplazando lo acumulado con ese peso (salto, caída)
    enum { TODO = 0, PIERNAS = 1, TRONCO = 2, SOBRE = 3 };

    // alturaDeseada > 0 reescala el modelo para que mida eso (m) de pie
    bool  cargar(Renderizador& r, const std::string& ruta, float alturaDeseada);
    // Agrega los clips de otro archivo con el mismo esqueleto. nombre vacío =
    // conserva el nombre original de cada animación.
    int   cargarClips(const std::string& ruta, const std::string& nombre = "");
    int   clip(const std::string& nombre) const;           // -1 si no existe
    float duracion(int clip) const;
    // Instante del clip en que la cadera está más baja (p. ej. el fondo de una sentadilla)
    float instanteCaderaMinima(int clip) const;
    int   cantidadClips() const { return (int)clips.size(); }
    const std::string& nombreClip(int i) const { return clips[i].nombre; }
    // Dibuja en el origen (los pies en y = 0, mirando a +z) con la pose mezclada
    void  dibujar(Renderizador& r, const std::vector<Capa>& capas) const;

    std::string nombre;
    float altura = 1.7f;           // altura final (m)
    int   triangulos = 0;

private:
    struct Nodo  { std::string nombre; int padre = -1; Vec3 t; Quat q; Vec3 s = Vec3(1, 1, 1); int zona = TRONCO; };
    struct Canal {
        int nodo = -1;
        std::vector<float> tp, tq, ts;
        std::vector<Vec3>  vp, vs;
        std::vector<Quat>  vq;
    };
    struct Clip  { std::string nombre; float duracion = 1; std::vector<Canal> canales; };
    struct Hueso { int nodo; Mat4 inversaBind; };
    struct Sub   { int primero = 0, cantidad = 0; GLuint tex = 0; Vec3 color = Vec3(1, 1, 1); };

    std::vector<Nodo>  nodos;
    std::vector<Clip>  clips;
    std::vector<Hueso> huesos;
    std::vector<Sub>   subs;
    int    nodoCadera = -1;        // raíz del esqueleto (se anula su traslación horizontal)
    Vec3   arribaCadera = Vec3(0, 1, 0);   // vertical expresada en el espacio del padre de la cadera
    Vec3   caderaRef;              // posición de la cadera en la pose de referencia (reposo)
    Mat4   ajuste;                 // escala y elevación para dejar los pies en y = 0
    // vértices de referencia (pose de enlace) e influencias
    std::vector<Vec3>  pos, nor;
    std::vector<float> uv;
    std::vector<int>   idx4;       // 4 huesos por vértice (-1 = libre)
    std::vector<float> peso4;
    std::vector<int>   nodoRigido; // malla sin huesos: sigue a este nodo
    std::vector<unsigned> indices;
    GLuint vbo = 0, ibo = 0;
    mutable std::vector<float> salida;   // búfer del skinning (pos, normal, uv)

    std::vector<std::vector<unsigned char>> imagenesSub;   // texturas comprimidas (solo al hornear)
    void subirGPU();
    void hornear(const std::string& ruta) const;
    bool cargarHorneado(Renderizador& r, const std::string& ruta);
    int  buscarNodo(const std::string& n) const;
    void muestrear(const Clip& c, float t, std::vector<Vec3>& T, std::vector<Quat>& Q, std::vector<Vec3>& S) const;
    void calcularPose(const std::vector<Capa>& capas, std::vector<Mat4>& global) const;
};
