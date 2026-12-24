// =====================================================================
//  Jugador.cpp — Movimiento del avatar, cámara y colisiones
// =====================================================================
#include "Jugador.h"
#include "Navegacion.h"
#include "Render.h"
#include "GL.h"
#include <GLFW/glfw3.h>

void Jugador::reiniciar(const Vec3& p, float y) {
    pos = p; vel = Vec3(); yaw = y; pitch = -5;
    agachado = corriendo = false;
    alturaOjos = 1.62f; distancia = 0; seMovio = false;
    velY = 0; enSuelo = true; saltoPedido = false; saltos = tropiezos = 0;
    tTropiezo = -1; tropezoAhora = aterrizoAhora = false; salud = 100;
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
                        const Vec3& aSuelo, bool control, float empuje, float probTropiezo, float factorPiso) {
    seMovio = false;
    tropezoAhora = aterrizoAhora = false;
    if (tTropiezo >= 0) {
        tTropiezo += dt;
        if (tTropiezo >= DURACION_TROPIEZO) { tTropiezo = -1; pose.tCaida = -1; }
    }
    const bool puedeMoverse = control && !aturdido();
    Vec3 dir;
    float ritmo = 1.0f;
    if (puedeMoverse && entradaExterna) {
        dir = dirExterna;
        corriendo = false;
    } else if (puedeMoverse) {
        float y = yaw * PI_F / 180.0f;
        Vec3 fw(std::sin(y), 0, -std::cos(y)), der(std::cos(y), 0, std::sin(y));
        if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS)    dir += fw;
        if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS)  dir -= fw;
        if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) dir += der;
        if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) dir -= der;
        if (glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS)  yaw -= 90.0f * dt;     // giro con flechas
        if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw += 90.0f * dt;
        const float palanca = std::min(1.0f, std::sqrt(palancaX * palancaX + palancaY * palancaY));
        if (longitud(dir) == 0 && palanca > 0.12f) {       // pantalla táctil: más inclinada, más rápido
            dir = fw * palancaY + der * palancaX;
            ritmo = std::max(0.35f, palanca);
        }
        corriendo = (correrTactil || glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS)
                    && !agachado && longitud(dir) > 0;
    }
    // agachado (cubriéndose) no se desplaza: solo puede girar la cabeza
    intentoAgachado = agachado && enSuelo && longitud(dir) > 0;
    if (agachado && enSuelo) dir = Vec3();
    float L = longitud(dir);
    if (L > 0) { dir = dir / L; seMovio = true; }
    else corriendo = false;

    // ---- salto: impulso vertical v0 = 3.4 m/s → altura máx. v0²/2g ≈ 0.59 m ----
    if (saltoPedido && puedeMoverse && enSuelo && !agachado) {
        velY = 3.4f;
        enSuelo = false;
        pose.tSalto = 0;
        ++saltos;
    }
    saltoPedido = false;

    float v = corriendo ? 3.4f : 1.5f * ritmo;
    v *= (1.0f - 0.55f * intens) * factorPiso;            // es difícil caminar durante el sismo y sobre vidrios
    if (!enSuelo) v = std::max(v, longitudXZ(vel));        // en el aire se conserva el impulso horizontal
    Vec3 deseada = dir * v;
    float control_ = enSuelo ? 10.0f : 1.5f;               // poco control en el aire
    if (aturdido()) { deseada = Vec3(); control_ = 4.0f; }
    vel += (deseada - vel) * std::min(1.0f, dt * control_);
    vel.y = 0;
    Vec3 antes = pos;
    Vec3 mov = vel * dt;
    if (!agachado && enSuelo) {                            // pérdida de equilibrio por la aceleración del suelo
        mov.x += -aSuelo.x * empuje * dt;
        mov.z += -aSuelo.z * empuje * dt;
    }
    mov.y = 0;
    // subpasos de ≤ 8 cm con colisión en cada uno: aunque un fotograma tarde, el
    // usuario no atraviesa muros (0,2 m), hojas de puerta ni el bloqueo
    const int sub = std::max(1, (int)std::ceil(longitudXZ(mov) / 0.08f));
    for (int k = 0; k < sub; ++k) {
        pos += mov * (1.0f / sub);
        if (k + 1 < sub) f.colisionCirculo(pos, radio, alturaOjos + 0.1f, pos.y, 0.3f);
    }

    // ---- tropiezo: caminar o correr de pie con el suelo moviéndose fuerte ----
    if (!aturdido() && enSuelo && !agachado && probTropiezo > 0 && intens > 0.45f && control) {
        float riesgo = probTropiezo * (intens - 0.4f) * (seMovio ? (corriendo ? 2.5f : 1.0f) : 0.25f);
        if (aleatorio(0, 1) < riesgo * dt) {
            tTropiezo = 0; pose.tCaida = 0; ++tropiezos; tropezoAhora = true;
            vel = vel * 0.3f;
        }
    }

    // ---- vertical: gravedad, aterrizaje y subir/bajar de escombros ----
    float suelo = f.alturaSuelo(pos, radio, pos.y + 0.32f);
    if (!enSuelo) {
        velY -= GRAV * dt;
        pos.y += velY * dt;
        if (pos.y <= suelo && velY <= 0) {
            pos.y = suelo; velY = 0; enSuelo = true; aterrizoAhora = true;
            pose.tSalto = -1;
            // aterrizar con el suelo en movimiento fuerte puede hacer perder el equilibrio
            if (probTropiezo > 0 && intens > 0.35f && aleatorio(0, 1) < 0.6f * intens) {
                tTropiezo = 0; pose.tCaida = 0; ++tropiezos; tropezoAhora = true;
            }
        }
    } else if (suelo > pos.y + 0.001f) {
        pos.y += std::min(suelo - pos.y, dt * 2.5f);       // sube un escalón bajo
    } else if (suelo < pos.y - 0.05f) {
        enSuelo = false; velY = 0;                         // bajó de un escombro: cae
    } else pos.y = suelo;

    float objetivo = agachado ? 0.85f : (aturdido() ? 0.95f : 1.62f);
    alturaOjos += (objetivo - alturaOjos) * std::min(1.0f, dt * 8.0f);
    int toque = f.colisionCirculo(pos, radio, alturaOjos + 0.1f, pos.y, 0.3f);
    {   // la cabeza, inclinada al cubrirse, tampoco atraviesa muros ni muebles
        float y = yaw * PI_F / 180.0f;
        f.contenerCuerpo(pos, Vec3(std::sin(y), 0, -std::cos(y)), alturaOjos + 0.1f, agachado ? 0.36f : 0.0f, false, radio, 0.3f);
        f.colisionCirculo(pos, radio, alturaOjos + 0.1f, pos.y, 0.3f);
    }
    float recorrido = distanciaXZ(pos, antes);
    distancia += recorrido;
    pose.avanzar(enSuelo ? recorrido : 0.0f, dt > 0 && enSuelo ? recorrido / dt : 0.0f, agachado, dt);
    return toque;
}

void Jugador::camara(const MundoFisico& f, Vec3& ojo, Vec3& objetivo, const std::vector<AABB>& hojas) const {
    Vec3 cabeza = pos + Vec3(0, alturaOjos, 0);
    if (vista == 0) {
        ojo = cabeza;
        objetivo = ojo + adelante();
        return;
    }
    // 3.ª persona: la cámara va detrás; 2.ª persona: delante, mirando al personaje.
    // En ambos casos avanza desde la cabeza y se detiene ante el primer sólido:
    // así nunca queda al otro lado de una pared (fuera del salón).
    float y = yaw * PI_F / 180.0f;
    Vec3 atras(-std::sin(y), 0, std::cos(y));
    if (vista == 1) atras = atras * -1.0f;
    const float alto = vista == 1 ? 0.15f : 0.55f;
    const float dMax = vista == 1 ? 2.2f : 2.8f;
    float d = 0.3f;
    for (float prueba = 0.3f; prueba <= dMax + 1e-3f; prueba += 0.05f) {
        Vec3 p = cabeza + atras * prueba + Vec3(0, alto * std::min(1.0f, prueba / dMax), 0);
        bool choca = false;
        auto toca = [&](const AABB& s) {
            return p.x > s.min.x - 0.15f && p.x < s.max.x + 0.15f && p.z > s.min.z - 0.15f && p.z < s.max.z + 0.15f &&
                   p.y > s.min.y && p.y < s.max.y;
        };
        for (const AABB& s : f.estaticos) if (toca(s)) { choca = true; break; }
        for (const AABB& s : hojas) if (toca(s)) { choca = true; break; }
        if (choca) break;
        d = prueba;
    }
    ojo = cabeza + atras * d + Vec3(0, alto * std::min(1.0f, d / dMax), 0);
    if (ojo.y > 3.0f) ojo.y = 3.0f;
    objetivo = vista == 1 ? cabeza - Vec3(0, 0.25f, 0) : cabeza + adelante() * 2.0f;
}

void Jugador::dibujar(Renderizador& r, const Personajes* personajes) const {
    // estudiante brigadista (polo naranja) o figura simple de respaldo
    if (personajes && modelo >= 0) personajes->dibujar(r, modelo, pos, 180.0f - yaw, pose);
    else GestorAgentes::dibujarPersona(r, pos, 180.0f - yaw, Vec3(1.0f, 0.45f, 0.05f), agachado ? 0.58f : 1.0f);
}
