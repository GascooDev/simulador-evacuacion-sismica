// =====================================================================
//  Personajes.cpp — Carga de los personajes con esqueleto y mezcla de clips
// =====================================================================
#include "Personajes.h"
#include <GL/glew.h>
#include <cstdio>
#include <cctype>
#include <fstream>
#include <sstream>

void PosePersona::avanzar(float distancia, float velocidad, bool agachar, float dt) {
    float objetivo = limitar(velocidad / 1.3f, 0.0f, 1.7f);
    marcha += (objetivo - marcha) * std::min(1.0f, dt * 8.0f);
    float zancada = (1.05f + 0.35f * std::min(marcha, 1.7f)) * escalaZancada;   // metros por ciclo (dos pasos)
    fase += distancia * 2.0f * PI_F / zancada;
    if (fase > 2.0f * PI_F) fase -= 2.0f * PI_F;
    agachado += ((agachar ? 1.0f : 0.0f) - agachado) * std::min(1.0f, dt * 5.0f);
    tiempo += dt;
    if (tSalto >= 0) tSalto += dt;
    if (tCaida >= 0) tCaida += dt;
    if (tGesto >= 0) tGesto += dt;
}

float Personajes::duracionGesto(int id) const {
    if (id < 0 || id >= (int)modelos.size()) return 0;
    int c = clips[modelos[id].animado].saludar;
    return c >= 0 ? animados[modelos[id].animado]->duracion(c) : 0.0f;
}

int Personajes::clipPorNombre(int id, const std::string& nombre) const {
    if (id < 0 || id >= (int)modelos.size()) return -1;
    return animados[modelos[id].animado]->clip(nombre);
}

float Personajes::duracionClip(int id, int clip) const {
    if (id < 0 || id >= (int)modelos.size() || clip < 0) return 0;
    return animados[modelos[id].animado]->duracion(clip);
}

// Busca un clip por nombre exacto o por palabra clave (sin distinguir mayúsculas)
static int buscarClip(const ModeloAnimado& a, std::initializer_list<const char*> claves) {
    for (const char* c : claves) { int k = a.clip(c); if (k >= 0) return k; }
    for (const char* c : claves)
        for (int i = 0; i < a.cantidadClips(); ++i) {
            std::string n = a.nombreClip(i), q = c;
            for (auto& ch : n) ch = (char)std::tolower((unsigned char)ch);
            for (auto& ch : q) ch = (char)std::tolower((unsigned char)ch);
            if (n.find(q) != std::string::npos) return i;
        }
    return -1;
}

// personajes3d.txt:  nombre  sexo  altura  archivo.glb  "descripción"
bool Personajes::cargar(Renderizador& r, const std::string& carpeta) {
    modelos.clear(); animados.clear(); clips.clear();
    std::ifstream f(carpeta + "/personajes3d.txt");
    if (!f) {
        std::printf("[Personajes] No se encontró %s/personajes3d.txt: se usarán figuras simples.\n", carpeta.c_str());
        return false;
    }
    std::string linea;
    while (std::getline(f, linea)) {
        if (linea.empty() || linea[0] == '#') continue;
        std::istringstream ss(linea);
        ModeloPersona m;
        std::string sexo;
        if (!(ss >> m.nombre >> sexo >> m.altura >> m.archivo)) continue;
        m.sexo = sexo.empty() ? 'H' : sexo[0];
        std::getline(ss, m.descripcion);
        size_t a = m.descripcion.find('"'), b = m.descripcion.rfind('"');
        if (a != std::string::npos && b > a) m.descripcion = m.descripcion.substr(a + 1, b - a - 1);
        auto anim = std::make_unique<ModeloAnimado>();
        if (!anim->cargar(r, carpeta + "/" + m.archivo, m.altura)) continue;
        ClipsPersona c;
        c.reposo     = buscarClip(*anim, {"reposo", "idle"});
        c.caminar    = buscarClip(*anim, {"caminar", "walking", "walk"});
        c.correr     = buscarClip(*anim, {"correr", "running", "run"});
        c.saltar     = buscarClip(*anim, {"saltar", "jump"});
        c.sentadilla = buscarClip(*anim, {"sentadilla", "squat", "hide"});
        c.cubrirse   = buscarClip(*anim, {"cubrirse", "head", "hide"});
        c.caer       = buscarClip(*anim, {"caer", "fall", "stumble"});
        c.saludar    = anim->clip("saludar");
        c.tSentadilla = anim->instanteCaderaMinima(c.sentadilla);
        c.tCubrirse   = anim->duracion(c.cubrirse) * 0.9f;
        m.animado = (int)animados.size();
        m.triangulos = anim->triangulos;
        animados.push_back(std::move(anim));
        clips.push_back(c);
        modelos.push_back(m);
    }
    std::printf("[Personajes] %d personajes con esqueleto cargados desde %s\n", (int)modelos.size(), carpeta.c_str());
    return !modelos.empty();
}

int Personajes::buscar(const std::string& nombre) const {
    for (int i = 0; i < (int)modelos.size(); ++i) if (modelos[i].nombre == nombre) return i;
    return -1;
}

// Mezcla de clips según el estado: reposo ↔ caminar ↔ correr (sincronizados
// con la zancada para que los pies no patinen), agacharse cubriéndose la nuca
// (piernas de la sentadilla + brazos sobre la cabeza), salto y caída.
void Personajes::dibujar(Renderizador& r, int id, const Vec3& pos, float yaw, const PosePersona& p) const {
    if (id < 0 || id >= (int)modelos.size()) return;
    const ModeloAnimado& a = *animados[modelos[id].animado];
    const ClipsPersona& c = clips[modelos[id].animado];
    const float ciclo = p.fase / (2.0f * PI_F);
    float mar = std::min(p.marcha, 1.7f);
    float wCorrer = c.correr >= 0 ? limitar((mar - 1.0f) / 0.6f, 0, 1) : 0.0f;
    float wCaminar = limitar(mar, 0, 1) * (1.0f - wCorrer);
    float wReposo = 1.0f - limitar(mar, 0, 1);
    std::vector<ModeloAnimado::Capa> capas;
    if (c.reposo >= 0 && wReposo > 0) capas.push_back({c.reposo, p.tiempo, wReposo});
    if (c.caminar >= 0 && wCaminar > 0) capas.push_back({c.caminar, ciclo * a.duracion(c.caminar), wCaminar});
    if (c.correr >= 0 && wCorrer > 0) capas.push_back({c.correr, ciclo * a.duracion(c.correr), wCorrer});
    float ag = limitar(p.agachado, 0, 1);
    if (ag > 0.01f) {
        if (c.sentadilla >= 0) capas.push_back({c.sentadilla, c.tSentadilla, ag, ModeloAnimado::PIERNAS});
        if (c.cubrirse >= 0) capas.push_back({c.cubrirse, c.tCubrirse, ag, ModeloAnimado::TRONCO});
    }
    if (p.tSalto >= 0 && c.saltar >= 0) {
        float d = a.duracion(c.saltar);
        float w = limitar(p.tSalto / 0.08f, 0, 1) * limitar((0.75f - p.tSalto) / 0.15f, 0, 1);
        // el clip se recorre en el tiempo de vuelo (~0,7 s): impulso → recogida → aterrizaje
        if (w > 0) capas.push_back({c.saltar, std::min(0.25f * d + p.tSalto / 0.7f * 0.6f * d, d), w, ModeloAnimado::SOBRE, true});
    }
    if (p.tGesto >= 0 && c.saludar >= 0) {      // gesto de saludo (solo tronco y brazos)
        float d = a.duracion(c.saludar);
        if (p.tGesto < d) capas.push_back({c.saludar, p.tGesto, 1.0f, ModeloAnimado::TRONCO});
    }
    if (p.clipLibre >= 0) {                      // clip completo con entrada y salida suaves
        float d = a.duracion(p.clipLibre);
        float w = limitar(std::min(p.tClip / 0.3f, (d - p.tClip) / 0.3f), 0, 1);
        if (w > 0) capas.push_back({p.clipLibre, std::min(p.tClip, d), w, ModeloAnimado::SOBRE});
    }
    if (p.tCaida >= 0 && c.caer >= 0) {
        float d = a.duracion(c.caer);
        float w = limitar(p.tCaida / 0.15f, 0, 1);
        capas.push_back({c.caer, std::min(p.tCaida, d * 0.98f), w, ModeloAnimado::SOBRE});
    }
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glRotatef(yaw, 0, 1, 0);
    a.dibujar(r, capas);
    glPopMatrix();
}
