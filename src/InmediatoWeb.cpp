// =====================================================================
//  InmediatoWeb.cpp — glBegin/glEnd para la versión web
//
//  La emulación de OpenGL antiguo de Emscripten solo acepta el modo
//  inmediato si cada vértice trae todos sus atributos. Esta capa recuerda
//  la normal, el color y la coordenada de textura vigentes (como OpenGL),
//  convierte GL_QUADS / GL_QUAD_STRIP / GL_POLYGON a triángulos y envía cada
//  bloque con arreglos de vértices intercalados (el camino rápido de la
//  emulación). En escritorio este archivo queda vacío.
// =====================================================================
#ifdef __EMSCRIPTEN__
#define INMEDIATO_SIN_MACROS
#include "GL.h"
#include <cstddef>
#include <vector>

namespace inmediato {
namespace {
struct V { float p[3], n[3], c[4], t[2]; };
GLenum modo = 0;
bool dentro = false;
V actual = {{0, 0, 0}, {0, 0, 1}, {1, 1, 1, 1}, {0, 0}};
std::vector<V> vs, tri;
}

void comenzar(GLenum m) { modo = m; dentro = true; vs.clear(); }

void vertice(float x, float y, float z) {
    V v = actual;
    v.p[0] = x; v.p[1] = y; v.p[2] = z;
    vs.push_back(v);
}
void normal(float x, float y, float z) { actual.n[0] = x; actual.n[1] = y; actual.n[2] = z; }
void color(float r, float g, float b, float a) {
    actual.c[0] = r; actual.c[1] = g; actual.c[2] = b; actual.c[3] = a;
    if (!dentro) glColor4f(r, g, b, a);          // también para lo que se dibuja con VBO
}
void uv(float s, float t) { actual.t[0] = s; actual.t[1] = t; }

void terminar() {
    dentro = false;
    glColor4f(actual.c[0], actual.c[1], actual.c[2], actual.c[3]);
    if (vs.empty()) return;
    GLenum m = modo;
    const std::vector<V>* datos = &vs;
    if (modo == GL_QUADS || modo == GL_QUAD_STRIP || modo == GL_POLYGON) {
        tri.clear();
        if (modo == GL_QUADS)
            for (size_t i = 0; i + 3 < vs.size(); i += 4)
                for (int k : {0, 1, 2, 0, 2, 3}) tri.push_back(vs[i + k]);
        else if (modo == GL_QUAD_STRIP)
            for (size_t i = 0; i + 3 < vs.size(); i += 2)
                for (int k : {0, 1, 3, 0, 3, 2}) tri.push_back(vs[i + k]);
        else
            for (size_t i = 1; i + 1 < vs.size(); ++i) { tri.push_back(vs[0]); tri.push_back(vs[i]); tri.push_back(vs[i + 1]); }
        datos = &tri;
        m = GL_TRIANGLES;
    }
    if (datos->empty()) return;
    const GLsizei paso = sizeof(V);
    const char* base = reinterpret_cast<const char*>(datos->data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, paso, base + offsetof(V, p));
    glNormalPointer(GL_FLOAT, paso, base + offsetof(V, n));
    glColorPointer(4, GL_FLOAT, paso, base + offsetof(V, c));
    glTexCoordPointer(2, GL_FLOAT, paso, base + offsetof(V, t));
    glDrawArrays(m, 0, (GLsizei)datos->size());
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
}
}   // namespace inmediato
#endif
