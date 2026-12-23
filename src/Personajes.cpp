// =====================================================================
//  Personajes.cpp — Carga y animación de los ocupantes articulados
// =====================================================================
#include "Personajes.h"
#include <GL/glew.h>
#include <cstdio>
#include <fstream>
#include <sstream>

static const char* NOMBRES_PARTE[PC_TOTAL] = {
    "cuerpo", "brazo_i", "antebrazo_i", "brazo_d", "antebrazo_d",
    "muslo_i", "pierna_i", "pie_i", "muslo_d", "pierna_d", "pie_d", "falda", "falda_agachada"};

void PosePersona::avanzar(float distancia, float velocidad, bool agachar, float dt) {
    float objetivo = limitar(velocidad / 1.3f, 0.0f, 1.7f);
    marcha += (objetivo - marcha) * std::min(1.0f, dt * 8.0f);
    float zancada = 1.05f + 0.35f * std::min(marcha, 1.7f);     // metros por ciclo (dos pasos)
    fase += distancia * 2.0f * PI_F / zancada;
    if (fase > 2.0f * PI_F) fase -= 2.0f * PI_F;
    agachado += ((agachar ? 1.0f : 0.0f) - agachado) * std::min(1.0f, dt * 5.0f);
}

bool Personajes::cargar(Renderizador& r, const std::string& carpeta) {
    modelos.clear();
    std::ifstream f(carpeta + "/personajes.txt");
    if (!f) {
        std::printf("[Personajes] No se encontró %s/personajes.txt: se usarán figuras simples.\n", carpeta.c_str());
        return false;
    }
    std::string linea;
    while (std::getline(f, linea)) {
        if (linea.empty() || linea[0] == '#') continue;
        std::istringstream ss(linea);
        ModeloPersona m;
        std::string sexo;
        if (!(ss >> m.nombre >> sexo >> m.altura >> m.caderaX >> m.caderaY >> m.rodillaY >> m.tobilloY
                 >> m.hombroX >> m.hombroY >> m.brazoL >> m.abduccion)) continue;
        m.sexo = sexo.empty() ? 'H' : sexo[0];
        std::getline(ss, m.descripcion);
        size_t a = m.descripcion.find('"'), b = m.descripcion.rfind('"');
        m.descripcion = (a != std::string::npos && b > a) ? m.descripcion.substr(a + 1, b - a - 1) : m.descripcion;
        std::vector<ParteModelo> partes;
        if (!r.cargarPartes(carpeta + "/" + m.nombre + ".obj", partes)) continue;
        int encontradas = 0;
        for (const auto& p : partes)
            for (int k = 0; k < PC_TOTAL; ++k)
                if (p.nombre == NOMBRES_PARTE[k]) {
                    m.partes[k] = p.malla;
                    m.triangulos += p.malla.numVertices / 3;
                    if (k < PC_FALDA) ++encontradas;          // las faldas son opcionales
                }
        if (encontradas < PC_FALDA) {
            std::printf("[Personajes] '%s' incompleto (%d/%d partes)\n", m.nombre.c_str(), encontradas, (int)PC_FALDA);
            continue;
        }
        modelos.push_back(m);
    }
    std::printf("[Personajes] %d personajes articulados cargados desde %s\n", (int)modelos.size(), carpeta.c_str());
    return !modelos.empty();
}

int Personajes::buscar(const std::string& nombre) const {
    for (int i = 0; i < (int)modelos.size(); ++i) if (modelos[i].nombre == nombre) return i;
    return -1;
}

// Giro "hacia adelante" de un miembro que cuelga en -y (lleva su extremo hacia +z)
static inline void girarAdelante(float grados) { glRotatef(-grados, 1, 0, 0); }

void Personajes::dibujar(Renderizador& r, int id, const Vec3& pos, float yaw, const PosePersona& p) const {
    if (id < 0 || id >= (int)modelos.size()) return;
    const ModeloPersona& m = modelos[id];
    const float a = limitar(p.agachado, 0, 1);
    const float amp = std::min(p.marcha, 1.7f) * (1.0f - a);
    const float s = std::sin(p.fase), c = std::cos(p.fase);
    const float Lt = m.caderaY - m.rodillaY, Ls = m.rodillaY - m.tobilloY;
    const float rad = PI_F / 180.0f;

    // ---- piernas: ángulos del muslo (adelante +) y flexión de rodilla ----
    float muslo[2], rodilla[2], altura[2];
    for (int k = 0; k < 2; ++k) {
        float sg = (k == 0) ? 1.0f : -1.0f;                       // la pierna derecha va en contrafase
        float avance = sg * c;                                     // > 0 mientras la pierna oscila hacia adelante
        muslo[k]   = sg * s * 24.0f * amp + a * 78.0f;
        rodilla[k] = amp * (5.0f + 48.0f * std::max(0.0f, avance)) + a * 138.0f;
        float t1 = muslo[k] * rad, t2 = (muslo[k] - rodilla[k]) * rad;
        altura[k] = Lt * std::cos(t1) + Ls * std::cos(t2) + m.tobilloY;
    }
    const float yCadera = std::max(altura[0], altura[1]);         // el pie de apoyo toca el piso

    // ---- tronco y brazos ----
    const float inclinacion = a * 32.0f + amp * 4.0f;
    float hombro[2], codo[2], abd[2];
    for (int k = 0; k < 2; ++k) {
        float sg = (k == 0) ? 1.0f : -1.0f;
        float andar = -sg * s * 20.0f * amp;                       // braceo opuesto a la pierna
        // protección: codos adelante a los lados de la cara y manos sobre la nuca
        hombro[k] = mezclar(andar, 172.0f, a);
        codo[k]   = mezclar(10.0f + 14.0f * amp, 138.0f, a);
        abd[k]    = m.abduccion + a * 30.0f;
    }

    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glRotatef(yaw, 0, 1, 0);

    // piernas (no se inclinan con el tronco)
    const int muslos[2] = {PC_MUSLO_I, PC_MUSLO_D}, piernas[2] = {PC_PIERNA_I, PC_PIERNA_D}, pies[2] = {PC_PIE_I, PC_PIE_D};
    for (int k = 0; k < 2; ++k) {
        glPushMatrix();
        glTranslatef(k == 0 ? m.caderaX : -m.caderaX, yCadera, 0);
        girarAdelante(muslo[k]);
        r.dibujarMalla(m.partes[muslos[k]]);
        glTranslatef(0, -Lt, 0);
        girarAdelante(-rodilla[k]);
        r.dibujarMalla(m.partes[piernas[k]]);
        glTranslatef(0, -Ls, 0);
        girarAdelante(rodilla[k] - muslo[k]);                      // el pie queda plano sobre el piso
        r.dibujarMalla(m.partes[pies[k]]);
        glPopMatrix();
    }

    // falda: cuelga de la cadera. Agachado se usa la versión modelada para esa pose
    // (cubre el regazo y cae por detrás); los ángulos deben coincidir con generar_personajes.py.
    if (a >= 0.5f && m.partes[PC_FALDA_AGACHADA].vbo) {
        glPushMatrix();
        glTranslatef(0, yCadera, 0);
        r.dibujarMalla(m.partes[PC_FALDA_AGACHADA]);
        glPopMatrix();
    } else if (m.partes[PC_FALDA].vbo) {
        glPushMatrix();
        glTranslatef(0, yCadera, 0);
        float giro = a * 40.0f + 0.25f * std::fabs(muslo[0] - muslo[1]) * (1.0f - a);
        girarAdelante(giro);
        // se acorta lo necesario para que el ruedo no atraviese el piso
        float largo = std::max(0.05f, -m.partes[PC_FALDA].minY);
        float caida = largo * std::cos(giro * rad);
        float sy = std::min(1.0f, (yCadera - 0.03f) / std::max(0.05f, caida));
        glScalef(1.0f + 0.10f * a, sy, 1.0f + 0.25f * a);
        r.dibujarMalla(m.partes[PC_FALDA]);
        glPopMatrix();
    }

    // tronco, cabeza y brazos
    glPushMatrix();
    glTranslatef(0, yCadera, 0);
    glRotatef(inclinacion, 1, 0, 0);
    r.dibujarMalla(m.partes[PC_CUERPO]);
    const int brazos[2] = {PC_BRAZO_I, PC_BRAZO_D}, antebrazos[2] = {PC_ANTEBRAZO_I, PC_ANTEBRAZO_D};
    for (int k = 0; k < 2; ++k) {
        float sg = (k == 0) ? 1.0f : -1.0f;
        glPushMatrix();
        glTranslatef(sg * m.hombroX, m.hombroY - m.caderaY, 0);
        glRotatef(sg * abd[k], 0, 0, 1);
        girarAdelante(hombro[k]);
        r.dibujarMalla(m.partes[brazos[k]]);
        glTranslatef(0, -m.brazoL, 0);
        if (a > 0.01f) glRotatef(-sg * 55.0f * a, 0, 1, 0);       // antebrazos hacia la nuca
        girarAdelante(codo[k]);
        r.dibujarMalla(m.partes[antebrazos[k]]);
        glPopMatrix();
    }
    glPopMatrix();
    glPopMatrix();
}
