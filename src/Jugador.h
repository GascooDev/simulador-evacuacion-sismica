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
    bool  agachado = false, corriendo = false;
    // cámara: 0 = primera persona (ojos), 1 = segunda persona (de frente, mirándolo),
    // 2 = tercera persona (detrás del hombro)
    int   vista = 2;
    bool  visible() const { return vista != 0; }      // el modelo se dibuja en 2.ª y 3.ª
    bool  intentoAgachado = false;     // intentó caminar estando agachado (aviso en el HUD)
    float alturaOjos = 1.62f;
    float radio = 0.30f;
    float distancia = 0;
    bool  seMovio = false;             // hubo intención de movimiento este fotograma
    float sensibilidad = 0.12f;
    bool  entradaExterna = false;      // piloto automático (modo demostración)
    Vec3  dirExterna;
    // palanca táctil: x = derecha, y = adelante, en [-1, 1] (0 = suelta)
    float palancaX = 0, palancaY = 0;
    bool  correrTactil = false;
    int   modelo = -1;                 // personaje 3D del usuario (tercera persona)
    PosePersona pose;

    // salto y apoyo (pos.y = altura de los pies: 0 en el piso, más si pisa escombros)
    float velY = 0;
    bool  enSuelo = true;
    bool  saltoPedido = false;
    int   saltos = 0, tropiezos = 0;
    // pérdida de equilibrio: mientras tTropiezo está en [0, DURACION_TROPIEZO) no hay control
    static constexpr float DURACION_TROPIEZO = 1.6f;
    float tTropiezo = -1;
    bool  tropezoAhora = false;        // se activó en este fotograma (para el evaluador)
    bool  aterrizoAhora = false;
    float salud = 100;                 // 0 = herido (el ejercicio termina)

    void reiniciar(const Vec3& p, float yawInicial);
    void raton(double dx, double dy);
    void saltar() { saltoPedido = true; }
    bool aturdido() const { return tTropiezo >= 0 && tTropiezo < DURACION_TROPIEZO; }
    // Devuelve el índice del obstáculo dinámico tocado (>=0), -1 si tocó un muro, -2 si nada.
    // empuje / probTropiezo vienen del nivel de dificultad; factorPiso < 1 al pisar vidrios.
    int  actualizar(GLFWwindow* w, float dt, const MundoFisico& f, float intensidad,
                    const Vec3& aSuelo, bool controlActivo, float empuje = 0.045f,
                    float probTropiezo = 0.0f, float factorPiso = 1.0f);
    Vec3 adelante() const;             // dirección de la mirada
    void camara(const MundoFisico& f, Vec3& ojo, Vec3& objetivo, const std::vector<AABB>& hojas = {}) const;   // hojas: puertas cerradas
    void dibujar(Renderizador& r, const Personajes* personajes) const;
};
