// =====================================================================
//  Jugador.cpp — Movimiento del avatar, cámara y colisiones
// =====================================================================
#include "Jugador.h"
#include "Navegacion.h"
#include "Render.h"
#include <GL/glew.h>
#include <GLFW/glfw3.h>

void Jugador::reiniciar(const Vec3& p, float y) {
    pos = p; vel = Vec3(); yaw = y; pitch = -5;
    agachado = corriendo = false;
    alturaOjos = 1.62f; distancia = 0; seMovio = false;
}

void Jugador::raton(double dx, double dy) {
    yaw += (float)dx * sensibilidad;
    pitch -= (float)dy * sensibilidad;
    pitch = limitar(pitch, -85, 85);
    if (yaw > 360) yaw -= 360;
    if (yaw < 0) yaw += 360;
}

Vec3 Jugador::adelante() const {
    float y = yaw * PI_F / 180.0f, p = pitch * PI_F / 180.0f;
    return Vec3(std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p));
}

int Jugador::actualizar(GLFWwindow* w, float dt, const MundoFisico& f, float intens,
                        const Vec3& aSuelo, bool control) {
    seMovio = false;
    Vec3 dir;
    if (control && entradaExterna) {
        dir = dirExterna;
        corriendo = false;
    } else if (control) {
        float y = yaw * PI_F / 180.0f;
        Vec3 fw(std::sin(y), 0, -std::cos(y)), der(std::cos(y), 0, std::sin(y));
        if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS)    dir += fw;
        if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS)  dir -= fw;
        if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) dir += der;
        if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) dir -= der;
        if (glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS)  yaw -= 90.0f * dt;     // giro con flechas
        if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw += 90.0f * dt;
        corriendo = (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS)
                    && !agachado && longitud(dir) > 0;
    }
    float L = longitud(dir);
    if (L > 0) { dir = dir / L; seMovio = true; }
    else corriendo = false;

    float v = agachado ? 0.6f : (corriendo ? 3.4f : 1.5f);
    v *= (1.0f - 0.55f * intens);                         // es difícil caminar durante el sismo
    Vec3 deseada = dir * v;
    vel += (deseada - vel) * std::min(1.0f, dt * 10.0f);
    Vec3 antes = pos;
    pos += vel * dt;
    if (!agachado) {                                       // pérdida de equilibrio por la aceleración del suelo
        pos.x += -aSuelo.x * 0.045f * dt;
        pos.z += -aSuelo.z * 0.045f * dt;
    }
    pos.y = 0;
    float objetivo = agachado ? 0.85f : 1.62f;
    alturaOjos += (objetivo - alturaOjos) * std::min(1.0f, dt * 8.0f);
    int toque = f.colisionCirculo(pos, radio, alturaOjos + 0.1f);
    float recorrido = distanciaXZ(pos, antes);
    distancia += recorrido;
    pose.avanzar(recorrido, dt > 0 ? recorrido / dt : 0.0f, agachado, dt);
    return toque;
}

void Jugador::camara(const MundoFisico& f, Vec3& ojo, Vec3& objetivo) const {
    Vec3 cabeza = pos + Vec3(0, alturaOjos, 0);
    if (!terceraPersona) {
        ojo = cabeza;
        objetivo = ojo + adelante();
        return;
    }
    // tercera persona: retrocede hasta no quedar dentro de un sólido
    float y = yaw * PI_F / 180.0f;
    Vec3 atras(-std::sin(y), 0, std::cos(y));
    float d = 2.8f;
    for (; d > 0.3f; d -= 0.1f) {
        Vec3 p = cabeza + atras * d + Vec3(0, 0.55f, 0);
        bool choca = false;
        for (const AABB& s : f.estaticos)
            if (p.x > s.min.x - 0.15f && p.x < s.max.x + 0.15f && p.z > s.min.z - 0.15f && p.z < s.max.z + 0.15f &&
                p.y > s.min.y && p.y < s.max.y) { choca = true; break; }
        if (!choca) break;
    }
    ojo = cabeza + atras * d + Vec3(0, 0.55f, 0);
    if (ojo.y > 3.0f) ojo.y = 3.0f;
    objetivo = cabeza + adelante() * 2.0f;
}

void Jugador::dibujar(Renderizador& r, const Personajes* personajes) const {
    // brigadista con chaleco naranja (modelo articulado o figura simple de respaldo)
    if (personajes && modelo >= 0) personajes->dibujar(r, modelo, pos, 180.0f - yaw, pose);
    else GestorAgentes::dibujarPersona(r, pos, 180.0f - yaw, Vec3(1.0f, 0.45f, 0.05f), agachado ? 0.58f : 1.0f);
}
