// =====================================================================
//  Jugador.h — Módulo 4: Interacción (avatar del usuario evacuado)
//  CU-12 Desplazarse, CU-13 Orientar la cámara, CU-14 Restricciones físicas
// =====================================================================
#pragma once
#include "Matematica.h"
#include "Fisica.h"
#include "Personajes.h"

struct GLFWwindow;

class Jugador {
public:
    Vec3  pos, vel;
    float yaw = 0, pitch = 0;          // grados
    bool  agachado = false, corriendo = false, terceraPersona = false;
    float alturaOjos = 1.62f;
    float radio = 0.30f;
    float distancia = 0;
    bool  seMovio = false;             // hubo intención de movimiento este fotograma
    float sensibilidad = 0.12f;
    bool  entradaExterna = false;      // piloto automático (modo demostración)
    Vec3  dirExterna;
    int   modelo = -1;                 // personaje 3D (brigadista) para la tercera persona
    PosePersona pose;

    void reiniciar(const Vec3& p, float yawInicial);
    void raton(double dx, double dy);
    // Devuelve el índice del obstáculo dinámico tocado (>=0), -1 si tocó un muro, -2 si nada
    int  actualizar(GLFWwindow* w, float dt, const MundoFisico& f, float intensidad,
                    const Vec3& aSuelo, bool controlActivo);
    Vec3 adelante() const;             // dirección de la mirada
    void camara(const MundoFisico& f, Vec3& ojo, Vec3& objetivo) const;
    void dibujar(Renderizador& r, const Personajes* personajes) const;
};
