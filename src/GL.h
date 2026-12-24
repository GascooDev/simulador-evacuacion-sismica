// =====================================================================
//  GL.h — OpenGL en escritorio (GLEW + freeglut + GLU) y en la web
//  (Emscripten con LEGACY_GL_EMULATION: traduce el OpenGL de función fija
//  a WebGL). En la web no hay freeglut: el texto sale del atlas de la
//  tipografía (HUD::cargarFuente) y las funciones de fuentes son vacías.
// =====================================================================
#pragma once
#ifdef __EMSCRIPTEN__
  #define GL_GLEXT_PROTOTYPES 1
  #include <GL/gl.h>
  #include <GL/glext.h>
  #include <GL/glu.h>
  // comprobaciones de GLEW: en la web se tratan como no disponibles
  #define GLEW_EXT_texture_filter_anisotropic 0
  #define GLEW_VERSION_3_0 0
  #define GLEW_ARB_framebuffer_object 0
  #define GLUT_BITMAP_TIMES_ROMAN_24 ((void*)1)
  #define GLUT_BITMAP_HELVETICA_18   ((void*)2)
  #define GLUT_BITMAP_HELVETICA_12   ((void*)3)
  #define GLUT_STROKE_ROMAN          ((void*)4)
  inline void glutBitmapString(void*, const unsigned char*) {}
  inline int  glutBitmapLength(void*, const unsigned char*) { return 0; }
  inline void glutStrokeCharacter(void*, int) {}
  inline int  glutStrokeWidth(void*, int) { return 0; }
  inline int  glutStrokeLength(void*, const unsigned char*) { return 0; }
  inline void glutStrokeString(void*, const unsigned char*) {}
  // gluLookAt de Emscripten pasa los argumentos en otro orden a gl-matrix y deja la
  // cámara mal ubicada: se usa el cálculo estándar de GLU
  #include <cmath>
  inline void gluLookAtWeb(double ex, double ey, double ez, double cx, double cy, double cz, double ux, double uy, double uz) {
      float f[3] = {(float)(cx - ex), (float)(cy - ey), (float)(cz - ez)};
      float lf = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); if (lf > 0) for (float& v : f) v /= lf;
      float u[3] = {(float)ux, (float)uy, (float)uz};
      float sv[3] = {f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2], f[0] * u[1] - f[1] * u[0]};
      float ls = std::sqrt(sv[0] * sv[0] + sv[1] * sv[1] + sv[2] * sv[2]); if (ls > 0) for (float& v : sv) v /= ls;
      float w[3] = {sv[1] * f[2] - sv[2] * f[1], sv[2] * f[0] - sv[0] * f[2], sv[0] * f[1] - sv[1] * f[0]};
      const float m[16] = {sv[0], w[0], -f[0], 0, sv[1], w[1], -f[1], 0, sv[2], w[2], -f[2], 0, 0, 0, 0, 1};
      glMultMatrixf(m);
      glTranslatef((float)-ex, (float)-ey, (float)-ez);
  }
  #define gluLookAt gluLookAtWeb
  // Dibujo inmediato propio (InmediatoWeb.cpp): la emulación de Emscripten exige que
  // cada vértice traiga todos sus atributos; aquí se recuerdan normal, color y uv
  // como en OpenGL real, los cuadriláteros pasan a triángulos y se dibuja de una vez.
  namespace inmediato {
    void comenzar(GLenum modo);
    void terminar();
    void vertice(float x, float y, float z);
    void normal(float x, float y, float z);
    void color(float r, float g, float b, float a);
    void uv(float s, float t);
  }
  #ifndef INMEDIATO_SIN_MACROS
    #define glBegin(m)          inmediato::comenzar(m)
    #define glEnd()             inmediato::terminar()
    #define glVertex2f(x, y)    inmediato::vertice((float)(x), (float)(y), 0.0f)
    #define glVertex3f(x, y, z) inmediato::vertice((float)(x), (float)(y), (float)(z))
    #define glNormal3f(x, y, z) inmediato::normal((float)(x), (float)(y), (float)(z))
    #define glColor3f(r, g, b)  inmediato::color((float)(r), (float)(g), (float)(b), 1.0f)
    #define glColor4f(r, g, b, a) inmediato::color((float)(r), (float)(g), (float)(b), (float)(a))
    #define glTexCoord2f(s, t)  inmediato::uv((float)(s), (float)(t))
  #endif
#else
  #include <GL/glew.h>
  #include <GL/freeglut.h>
  #include <GL/glu.h>
#endif
