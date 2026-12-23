// =====================================================================
//  HUD.cpp — Dibujo 2D de la interfaz
// =====================================================================
#include "HUD.h"
#include "Escenario.h"
#include "Navegacion.h"
#include "Jugador.h"
#include <GL/glew.h>
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <algorithm>
#include <cmath>

namespace HUD {
void* FUENTE_GRANDE  = GLUT_BITMAP_TIMES_ROMAN_24;
void* FUENTE_NORMAL  = GLUT_BITMAP_HELVETICA_18;
void* FUENTE_PEQUENA = GLUT_BITMAP_HELVETICA_12;

// Las fuentes bitmap de GLUT usan Latin-1: convertimos desde UTF-8 (tildes, ñ, ¡, ¿)
static std::string aLatin1(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) o += (char)c;
        else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            unsigned cp = ((c & 0x1F) << 6) | ((unsigned char)s[i + 1] & 0x3F);
            o += cp < 256 ? (char)cp : '?';
            ++i;
        } else {
            i += (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
            o += '-';
        }
    }
    return o;
}

// ---- texto vectorial ----
// cada carácter: letra ASCII base + marca (0 nada, 1 tilde aguda, 2 virgulilla, 3 diéresis)
struct Glifo { int c; int marca; };
static std::vector<Glifo> glifos(const std::string& s) {
    std::vector<Glifo> g;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { g.push_back({c, 0}); continue; }
        unsigned cp = 0;
        if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) { cp = ((c & 0x1F) << 6) | ((unsigned char)s[i + 1] & 0x3F); ++i; }
        else { i += (c & 0xF0) == 0xE0 ? 2 : 3; g.push_back({'-', 0}); continue; }
        static const char* agudas = "AEIOUaeiou";
        const unsigned codA[] = {0xC1, 0xC9, 0xCD, 0xD3, 0xDA, 0xE1, 0xE9, 0xED, 0xF3, 0xFA};
        bool hecho = false;
        for (int k = 0; k < 10 && !hecho; ++k) if (cp == codA[k]) { g.push_back({agudas[k], 1}); hecho = true; }
        if (hecho) continue;
        if (cp == 0xD1) g.push_back({'N', 2});
        else if (cp == 0xF1) g.push_back({'n', 2});
        else if (cp == 0xDC) g.push_back({'U', 3});
        else if (cp == 0xFC) g.push_back({'u', 3});
        else if (cp == 0xA1) g.push_back({'!', 4});          // ¡ (signo invertido)
        else if (cp == 0xBF) g.push_back({'?', 4});          // ¿
        else g.push_back({'?', 0});
    }
    return g;
}

float anchoVector(const std::string& s, float alto) {
    float w = 0;
    for (const auto& g : glifos(s)) w += g.c == ' ' ? 52.0f : glutStrokeWidth(GLUT_STROKE_ROMAN, g.c);
    return w * alto / 119.05f;
}

static void trazar(const std::vector<Glifo>& gs) {
    for (const auto& g : gs) {
        if (g.c == ' ') { glTranslatef(52, 0, 0); continue; }   // espacio más angosto que el de la fuente
        float w = (float)glutStrokeWidth(GLUT_STROKE_ROMAN, g.c);
        bool mayus = g.c >= 'A' && g.c <= 'Z';
        float ym = mayus ? 128.0f : 92.0f;                   // altura sobre la letra
        if (g.marca == 4) {                                  // ¡ ¿: el signo, girado 180°
            glPushMatrix(); glTranslatef(w, 100, 0); glRotatef(180, 0, 0, 1);
            glutStrokeCharacter(GLUT_STROKE_ROMAN, g.c);
            glPopMatrix(); glTranslatef(w, 0, 0);
            continue;
        }
        glPushMatrix();
        glutStrokeCharacter(GLUT_STROKE_ROMAN, g.c);
        glPopMatrix();
        glBegin(GL_LINES);
        if (g.marca == 1) { glVertex2f(w * 0.42f, ym); glVertex2f(w * 0.66f, ym + 22); }
        if (g.marca == 2) {
            glVertex2f(w * 0.22f, ym + 4); glVertex2f(w * 0.40f, ym + 16);
            glVertex2f(w * 0.40f, ym + 16); glVertex2f(w * 0.60f, ym + 6);
            glVertex2f(w * 0.60f, ym + 6); glVertex2f(w * 0.78f, ym + 18);
        }
        if (g.marca == 3) { glVertex2f(w * 0.35f, ym + 6); glVertex2f(w * 0.35f, ym + 14); glVertex2f(w * 0.65f, ym + 6); glVertex2f(w * 0.65f, ym + 14); }
        glEnd();
        glTranslatef(w, 0, 0);
    }
}

void textoVector(float cx, float y, const std::string& s, float alto, const Vec3& c, float grosor, float a) {
    auto gs = glifos(s);
    const float esc = alto / 119.05f, w = anchoVector(s, alto);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    for (int pasada = 0; pasada < 2; ++pasada) {             // 0: sombra, 1: texto
        float d = pasada == 0 ? std::max(2.0f, alto * 0.05f) : 0.0f;
        glLineWidth(pasada == 0 ? grosor + 2.0f : grosor);
        if (pasada == 0) glColor4f(0, 0, 0, 0.55f * a); else glColor4f(c.x, c.y, c.z, a);
        glPushMatrix();
        glTranslatef(cx - w * 0.5f + d, y - d, 0);
        glScalef(esc, esc, 1);
        trazar(gs);
        glPopMatrix();
    }
    glLineWidth(1.0f);
    glDisable(GL_LINE_SMOOTH);
}

void estrella(float cx, float cy, float r, const Vec3& c, float a, bool rellena) {
    auto punta = [&](int k) {
        float ang = 1.5707963f + k * 3.14159265f / 5.0f, rr = (k % 2) ? r * 0.45f : r;
        glVertex2f(cx + std::cos(ang) * rr, cy + std::sin(ang) * rr);
    };
    if (rellena) {
        glColor4f(c.x, c.y, c.z, a);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);
        for (int k = 0; k <= 10; ++k) punta(k);
        glEnd();
    }
    glEnable(GL_LINE_SMOOTH);
    glLineWidth(2.5f);
    glColor4f(rellena ? c.x * 0.6f : c.x, rellena ? c.y * 0.6f : c.y, rellena ? c.z * 0.6f : c.z, a);
    glBegin(GL_LINE_LOOP);
    for (int k = 0; k < 10; ++k) punta(k);
    glEnd();
    glLineWidth(1.0f);
    glDisable(GL_LINE_SMOOTH);
}

void marco(float x, float y, float w, float h, const Vec3& c, float a, float grosor) {
    glLineWidth(grosor);
    glColor4f(c.x, c.y, c.z, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
    glLineWidth(1.0f);
}

void degradado(float x, float y, float w, float h, const Vec3& c, float a0, float a1) {
    glBegin(GL_QUADS);
    glColor4f(c.x, c.y, c.z, a0); glVertex2f(x, y); glVertex2f(x + w, y);
    glColor4f(c.x, c.y, c.z, a1); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

void inicio2D(int w, int h) {
    glUseProgram(0);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void fin2D() {
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

int anchoTexto(const std::string& s, void* fuente) {
    std::string l = aLatin1(s);
    return glutBitmapLength(fuente, (const unsigned char*)l.c_str());
}

void texto(float x, float y, const std::string& s, void* fuente, const Vec3& c, float a) {
    std::string l = aLatin1(s);
    glColor4f(0, 0, 0, 0.75f * a);                       // sombra
    glRasterPos2f(x + 1.5f, y - 1.5f);
    glutBitmapString(fuente, (const unsigned char*)l.c_str());
    glColor4f(c.x, c.y, c.z, a);
    glRasterPos2f(x, y);
    glutBitmapString(fuente, (const unsigned char*)l.c_str());
}

void textoCentrado(float cx, float y, const std::string& s, void* fuente, const Vec3& c, float a) {
    texto(cx - anchoTexto(s, fuente) * 0.5f, y, s, fuente, c, a);
}

void panel(float x, float y, float w, float h, const Vec3& c, float a) {
    glColor4f(c.x, c.y, c.z, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
    glColor4f(1, 1, 1, 0.15f * (a > 0.3f ? 1.0f : 0.5f));
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

void barra(float x, float y, float w, float h, float v, const Vec3& c) {
    panel(x, y, w, h, Vec3(0, 0, 0), 0.5f);
    v = limitar(v, 0, 1);
    glColor4f(c.x, c.y, c.z, 0.9f);
    glBegin(GL_QUADS);
    glVertex2f(x + 2, y + 2); glVertex2f(x + 2 + (w - 4) * v, y + 2);
    glVertex2f(x + 2 + (w - 4) * v, y + h - 2); glVertex2f(x + 2, y + h - 2);
    glEnd();
}

// Minimapa en planta: x → derecha, z → arriba
void minimapa(float x, float y, float w, float h, const Escenario& e, const MundoFisico& f,
              const GestorAgentes& ag, const Jugador& j, const std::vector<Vec3>& ruta, bool mostrarRuta) {
    const float X0 = -22, Z0 = -18, X1 = 22, Z1 = 33;
    float s = std::min(w / (X1 - X0), h / (Z1 - Z0));
    auto M = [&](const Vec3& p, float& mx, float& my) { mx = x + (p.x - X0) * s; my = y + (p.z - Z0) * s; };
    auto rect = [&](const AABB& a, const Vec3& c, float al) {
        float ax, ay, bx, by;
        M(Vec3(std::max(a.min.x, X0), 0, std::max(a.min.z, Z0)), ax, ay);
        M(Vec3(std::min(a.max.x, X1), 0, std::min(a.max.z, Z1)), bx, by);
        if (bx <= ax || by <= ay) return;
        glColor4f(c.x, c.y, c.z, al);
        glBegin(GL_QUADS); glVertex2f(ax, ay); glVertex2f(bx, ay); glVertex2f(bx, by); glVertex2f(ax, by); glEnd();
    };
    panel(x - 4, y - 4, (X1 - X0) * s + 8, (Z1 - Z0) * s + 8, Vec3(0.02f, 0.05f, 0.03f), 0.75f);
    rect(AABB(Vec3(X0, 0, Z0), Vec3(X1, 0, Z1)), Vec3(0.20f, 0.35f, 0.18f), 0.85f);
    rect(AABB(Vec3(-20.4f, 0, -16.6f), Vec3(20.4f, 0, 16.6f)), Vec3(0.24f, 0.45f, 0.20f), 0.9f);   // parque
    for (const auto& a : e.aguaCajas) rect(a, Vec3(0.2f, 0.45f, 0.85f), 0.95f);
    for (const auto& o : e.obstaculosParque) if (o.max.y < 1.19f || o.max.y > 1.21f) rect(o, Vec3(0.45f, 0.35f, 0.2f), 0.9f);
    rect(e.edificio, Vec3(0.55f, 0.55f, 0.55f), 0.95f);
    // radios de caída de postes y árboles (rojo) y el punto de reunión fuera de todos
    glLineWidth(1.0f);
    for (const auto& z : e.peligros) {
        if (z.tipo == Escenario::PE_CABLE) continue;
        glColor4f(z.tipo == Escenario::PE_POSTE ? 1.0f : 0.95f, z.tipo == Escenario::PE_POSTE ? 0.25f : 0.55f, 0.15f, 0.55f);
        glBegin(GL_LINE_LOOP);
        for (int k = 0; k < 20; ++k) {
            float a = k * 6.2832f / 20, mx, my;
            M(z.c + Vec3(std::cos(a) * z.radio, 0, std::sin(a) * z.radio), mx, my);
            glVertex2f(mx, my);
        }
        glEnd();
    }
    rect(e.puntoReunion, Vec3(0.1f, 0.85f, 0.35f), 0.9f);
    for (const auto& z : e.zonas) rect(z.area, Vec3(0.1f, 0.8f, 0.3f), 0.9f);
    for (const auto& m : e.muros) if (m.caja.max.y > 1.0f || m.caja.min.y < 0.5f) rect(m.caja, Vec3(0.12f, 0.12f, 0.14f), 1.0f);
    for (const auto& sa : e.salidas) rect(sa.umbral, Vec3(0.2f, 1.0f, 0.4f), 1.0f);
    for (const auto& b : f.cuerpos) {
        if (!b.activo || b.tope() < 0.3f) continue;
        bool escombro = b.tipo == T_ESCOMBRO || b.tipo == T_VIGA || b.tipo == T_PLANCHA;
        rect(b.caja(), escombro ? Vec3(0.9f, 0.25f, 0.15f) : Vec3(0.55f, 0.40f, 0.25f), 0.95f);
    }
    if (mostrarRuta && ruta.size() > 1) {
        glLineWidth(2.5f);
        glColor4f(1.0f, 0.9f, 0.1f, 0.95f);
        glBegin(GL_LINE_STRIP);
        for (const auto& p : ruta) { float mx, my; M(p, mx, my); glVertex2f(mx, my); }
        glEnd();
        glLineWidth(1);
    }
    glPointSize(6);
    glBegin(GL_POINTS);
    for (const auto& a : ag.agentes) {
        float mx, my; M(a.pos, mx, my);
        glColor4f(a.colorRopa.x, a.colorRopa.y, a.colorRopa.z, 1);
        glVertex2f(mx, my);
    }
    glEnd();
    glPointSize(1);
    // jugador: triángulo orientado
    float px, py; M(j.pos, px, py);
    float yw = j.yaw * PI_F / 180.0f;
    float fx = std::sin(yw), fy = -std::cos(yw);  // adelante en el mundo = (sin yaw, -cos yaw) en (x, z)
    glColor4f(1, 0.85f, 0.1f, 1);
    glBegin(GL_TRIANGLES);
    glVertex2f(px + fx * 9, py + fy * 9);
    glVertex2f(px - fy * 5 - fx * 4, py + fx * 5 - fy * 4);
    glVertex2f(px + fy * 5 - fx * 4, py - fx * 5 - fy * 4);
    glEnd();
    texto(x + 4, y + (Z1 - Z0) * s - 14, "Mapa [M]", FUENTE_PEQUENA, Vec3(1, 1, 1), 0.9f);
}
}  // namespace HUD
