// =====================================================================
//  Render.cpp — Shaders GLSL, VBOs y carga de modelos con Assimp
// =====================================================================
#include "Render.h"
#include "GL.h"
#ifndef SIN_ASSIMP
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#endif
#include "Cache.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include "externo/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "externo/stb_image_write.h"

// ---------------------------------------------------------------------
//  Shaders (GLSL 1.20, perfil de compatibilidad: usan gl_Vertex/gl_Normal,
//  por eso funcionan tanto con VBOs como con cuádricas GLU)
// ---------------------------------------------------------------------
static const char* VERT = R"(
uniform mat4 uInvVista;
varying vec3 vNormal;
varying vec3 vPosOjo;
varying vec3 vPosMundo;
varying vec4 vColor;
varying vec2 vUV;
void main() {
    vUV       = gl_MultiTexCoord0.xy;
    vec4 pe   = gl_ModelViewMatrix * gl_Vertex;      // espacio de cámara (V·M·v)
    vPosOjo   = pe.xyz;
#ifdef WEB
    vNormal   = normalize((gl_ModelViewMatrix * vec4(gl_Normal, 0.0)).xyz);   // la emulación no trae gl_NormalMatrix
#else
    vNormal   = normalize(gl_NormalMatrix * gl_Normal);
#endif
    vPosMundo = (uInvVista * pe).xyz;
    vColor    = gl_Color;
    gl_Position = gl_ProjectionMatrix * pe;          // v_clip = P·V·M·v
}
)";

static const char* FRAG = R"(
#define MAX_LUCES 16
uniform int   uNumLuces;
uniform vec3  uLuzPos[MAX_LUCES];
uniform vec3  uLuzCol[MAX_LUCES];
uniform vec3  uSolDir;
uniform vec3  uSolCol;
uniform vec3  uAmbiente;
uniform float uEmisivo;
uniform int   uPatron;
uniform float uAlfa;
uniform float uBrillo;
uniform float uPolvo;
uniform vec3  uColorPolvo;
uniform vec4  uInterior;      // rectángulo (xmin, zmin, xmax, zmax) bajo techo
uniform float uSolInterior;   // fracción de luz solar que entra por las ventanas
uniform int   uConTextura;
uniform sampler2D uTextura;
uniform int   uUsarSombra;
uniform mat4  uMatSombra;          // mundo → coordenadas del mapa de sombras
#ifndef WEB
uniform sampler2DShadow uSombra;
#endif
varying vec3 vNormal;
varying vec3 vPosOjo;
varying vec3 vPosMundo;
varying vec4 vColor;
varying vec2 vUV;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

// fracción de luz solar que llega (1 = iluminado), PCF de 3x3 muestras
float luzSol() {
#ifdef WEB
    return 1.0;                              // la versión web no tiene mapa de sombras
#else
    if (uUsarSombra == 0) return 1.0;
    vec4 c = uMatSombra * vec4(vPosMundo, 1.0);
    if (c.x < 0.0 || c.x > 1.0 || c.y < 0.0 || c.y > 1.0 || c.z > 1.0) return 1.0;
    float s = 0.0, d = 1.0 / 2048.0;
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j)
            s += shadow2D(uSombra, vec3(c.xy + vec2(float(i), float(j)) * d * 1.5, c.z - 0.0015)).r;
    return s / 9.0;
#endif
}

void main() {
    vec3 base = vColor.rgb;
    float alfaTex = 1.0;
    if (uConTextura == 1) {                  // textura difusa (modelos PBR de Meshy)
        vec4 t = texture2D(uTextura, vUV);
        if (t.a < 0.35) discard;             // recortes (cabello, hojas)
        base *= t.rgb;
        alfaTex = t.a;
    }
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;

    // ---- patrones procedurales ----
    float grieta = 0.0;
    if (uPatron == 8) {                      // vidrio estallado: bordes de celdas de Voronoi (3D)
        vec3 q = vPosMundo * 11.0;
        vec3 c = floor(q);
        float d1 = 9.0, d2 = 9.0;
        for (int i = -1; i <= 1; ++i)
            for (int j = -1; j <= 1; ++j)
                for (int k = -1; k <= 1; ++k) {
                    vec3 g = c + vec3(float(i), float(j), float(k));
                    vec3 o = vec3(hash(g.xy + g.z * 7.1), hash(g.yz + g.x * 3.7), hash(g.zx + g.y * 5.3));
                    float d = length(g + o - q);
                    if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
                }
        grieta = 1.0 - smoothstep(0.02, 0.09, d2 - d1);
        base = mix(base, vec3(0.95, 0.97, 1.0), grieta);
    }
    if (uPatron == 1) {                      // baldosas de 0.6 m
        vec2 t = vPosMundo.xz / 0.6;
        vec2 f = fract(t);
        float junta = clamp(step(f.x, 0.025) + step(f.y, 0.025), 0.0, 1.0);
        float ch = mod(floor(t.x) + floor(t.y), 2.0);
        base *= mix(0.94, 1.04, ch);
        base = mix(base, base * 0.62, junta);
    } else if (uPatron == 2) {               // césped
        float h = hash(floor(vPosMundo.xz * 3.0));
        float h2 = hash(floor(vPosMundo.xz * 0.7) + 7.0);
        base *= 0.80 + 0.22 * h + 0.12 * h2;
    } else if (uPatron == 3) {               // franjas (zona segura)
        float s = step(0.5, fract((vPosMundo.x + vPosMundo.z) * 2.2));
        base = mix(base, vec3(0.95), s * 0.5);
    } else if (uPatron == 4) {               // concreto
        float h = hash(floor(vPosMundo.xz * 9.0) + floor(vPosMundo.y * 9.0));
        base *= 0.86 + 0.18 * h;
    } else if (uPatron == 5) {               // muro con zócalo
        if (vPosMundo.y < 1.0) base *= vec3(0.78, 0.80, 0.86);
        if (abs(vPosMundo.y - 1.0) < 0.02) base *= 0.6;
    } else if (uPatron == 7) {               // tejas de arcilla: hileras escalonadas y canales
        float fila = vPosMundo.y / 0.09 + abs(vPosMundo.x) * 0.0;
        float f = fract(fila);
        float col = vPosMundo.z / 0.32 + 0.5 * floor(fila);
        float curva = sin(fract(col) * 3.14159);
        float h = hash(vec2(floor(col), floor(fila)));
        base *= (0.78 + 0.22 * curva) * (0.88 + 0.2 * h);
        base = mix(base, base * 0.55, step(f, 0.12));
    } else if (uPatron == 6) {               // pista con veredas
        float h = hash(floor(vPosMundo.xz * 5.0));
        base *= 0.9 + 0.1 * h;
    }

    // ---- Phong: I = ka·Ia + Σ [kd·(n·l)·Id + ks·(r·v)^a·Is] ----
    vec3 v = normalize(-vPosOjo);
    float bajoTecho = (vPosMundo.x > uInterior.x && vPosMundo.x < uInterior.z &&
                       vPosMundo.z > uInterior.y && vPosMundo.z < uInterior.w && vPosMundo.y < 3.19) ? 1.0 : 0.0;
    vec3 sol = uSolCol * mix(1.0, uSolInterior, bajoTecho) * mix(0.25, 1.0, luzSol());
    vec3 difusa = uAmbiente * (0.70 + 0.30 * n.y) * mix(1.25, 1.0, bajoTecho);   // ambiente hemisférico
    vec3 l = normalize(-uSolDir);
    difusa += sol * max(dot(n, l), 0.0);
    vec3 especular = sol * pow(max(dot(reflect(-l, n), v), 0.0), 24.0) * uBrillo;
    for (int i = 0; i < MAX_LUCES; ++i) {
        if (i >= uNumLuces) break;
        vec3 L = uLuzPos[i] - vPosOjo;
        float d = length(L);
        L /= d;
        float at = 1.0 / (1.0 + 0.20 * d + 0.16 * d * d);
        difusa += uLuzCol[i] * max(dot(n, L), 0.0) * at;
        especular += uLuzCol[i] * pow(max(dot(reflect(-L, n), v), 0.0), 24.0) * at * uBrillo;
    }
    vec3 color = base * difusa + especular + base * uEmisivo;
    // polvo en suspensión durante el sismo (niebla exponencial)
    float niebla = clamp(uPolvo * (1.0 - exp(-length(vPosOjo) * 0.15)), 0.0, 0.85);
    color = mix(color, uColorPolvo, niebla);
    float alfa = vColor.a * uAlfa;
    if (uPatron == 8) alfa = mix(alfa, 0.95, grieta);      // las grietas se ven blancas y opacas
    gl_FragColor = vec4(color, alfa);
}
)";

GLuint Renderizador::compilar(GLenum tipo, const char* fuente) {
    GLuint s = glCreateShader(tipo);
#ifdef __EMSCRIPTEN__
    std::string texto = std::string("#define WEB 1\n") + fuente;        // GLSL ES 1.00 (la emulación lo adapta)
#else
    std::string texto = std::string("#version 120\n") + fuente;
#endif
    const char* fuentes = texto.c_str();
    glShaderSource(s, 1, &fuentes, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::printf("[Render] Error compilando shader:\n%s\n", log);
    }
    return s;
}

bool Renderizador::inicializar() {
    GLuint vs = compilar(GL_VERTEX_SHADER, VERT);
    GLuint fs = compilar(GL_FRAGMENT_SHADER, FRAG);
    programa = glCreateProgram();
    glAttachShader(programa, vs);
    glAttachShader(programa, fs);
    glLinkProgram(programa);
    GLint ok = 0;
    glGetProgramiv(programa, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(programa, sizeof(log), nullptr, log);
        std::printf("[Render] Error enlazando el programa:\n%s\n", log);
        return false;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    uInvVista = glGetUniformLocation(programa, "uInvVista");
    uNumLuces = glGetUniformLocation(programa, "uNumLuces");
    uLuzPos   = glGetUniformLocation(programa, "uLuzPos");
    uLuzCol   = glGetUniformLocation(programa, "uLuzCol");
    uSolDir   = glGetUniformLocation(programa, "uSolDir");
    uSolCol   = glGetUniformLocation(programa, "uSolCol");
    uAmbiente = glGetUniformLocation(programa, "uAmbiente");
    uEmisivo  = glGetUniformLocation(programa, "uEmisivo");
    uPatron   = glGetUniformLocation(programa, "uPatron");
    uAlfa     = glGetUniformLocation(programa, "uAlfa");
    uBrillo   = glGetUniformLocation(programa, "uBrillo");
    uPolvo    = glGetUniformLocation(programa, "uPolvo");
    uColorPolvo = glGetUniformLocation(programa, "uColorPolvo");
    uInterior = glGetUniformLocation(programa, "uInterior");
    uSolInterior = glGetUniformLocation(programa, "uSolInterior");
    uConTextura = glGetUniformLocation(programa, "uConTextura");
    uTextura  = glGetUniformLocation(programa, "uTextura");
    uMatSombra = glGetUniformLocation(programa, "uMatSombra");
    uSombra   = glGetUniformLocation(programa, "uSombra");
    uUsarSombra = glGetUniformLocation(programa, "uUsarSombra");

    // cubo unitario [-1,1]³ con normales por cara (sin color: lo pone glColor)
    std::vector<float> datos;
    {
        const float P[8][3] = {{-1,-1,-1},{1,-1,-1},{-1,1,-1},{1,1,-1},{-1,-1,1},{1,-1,1},{-1,1,1},{1,1,1}};
        const int CARAS[6][4] = {{1,3,7,5},{0,4,6,2},{2,6,7,3},{0,1,5,4},{4,5,7,6},{0,2,3,1}};
        const float N[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        for (int f = 0; f < 6; ++f) {
            int idx[6] = {CARAS[f][0], CARAS[f][1], CARAS[f][2], CARAS[f][0], CARAS[f][2], CARAS[f][3]};
            for (int k = 0; k < 6; ++k) {
                datos.insert(datos.end(), {P[idx[k]][0], P[idx[k]][1], P[idx[k]][2], N[f][0], N[f][1], N[f][2]});
            }
        }
    }
    cubo = subirMalla(datos, false);
    usarShader(true);
    emisivo(0); patron(0); alfa(1); brillo(0.25f); polvo(0, Vec3(0.6f, 0.55f, 0.5f));
    glUniform1i(uTextura, 0);
    glUniform1i(uConTextura, 0);
    glUniform1i(uUsarSombra, 0);
    usarShader(false);
    return true;
}

Malla Renderizador::subirMalla(const std::vector<float>& datos, bool conColor, bool conUV) {
    Malla m;
    m.conColor = conColor;
    m.conUV = conUV;
    m.numVertices = (int)datos.size() / (6 + (conColor ? 3 : 0) + (conUV ? 2 : 0));
    glGenBuffers(1, &m.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, datos.size() * sizeof(float), datos.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return m;
}

// Lote estático: todas las cajas en un solo VBO → 1 draw call (batching)
Malla Renderizador::crearLote(const std::vector<CajaColor>& cajas, bool omitirBase) {
    std::vector<float> d;
    d.reserve(cajas.size() * 36 * 9);
    const int CARAS[6][4] = {{1,3,7,5},{0,4,6,2},{2,6,7,3},{0,1,5,4},{4,5,7,6},{0,2,3,1}};
    const float N[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for (const auto& cc : cajas) {
        Vec3 p[8];
        for (int i = 0; i < 8; ++i)
            p[i] = Vec3(i & 1 ? cc.caja.max.x : cc.caja.min.x,
                        i & 2 ? cc.caja.max.y : cc.caja.min.y,
                        i & 4 ? cc.caja.max.z : cc.caja.min.z);
        for (int f = 0; f < 6; ++f) {
            if (omitirBase && f == 3) continue;
            int idx[6] = {CARAS[f][0], CARAS[f][1], CARAS[f][2], CARAS[f][0], CARAS[f][2], CARAS[f][3]};
            for (int k = 0; k < 6; ++k) {
                const Vec3& v = p[idx[k]];
                d.insert(d.end(), {v.x, v.y, v.z, N[f][0], N[f][1], N[f][2], cc.color.x, cc.color.y, cc.color.z});
            }
        }
    }
    return subirMalla(d, true);
}

void Renderizador::dibujarMalla(const Malla& m) {
    if (!m.vbo) return;
    int floats = 6 + (m.conColor ? 3 : 0) + (m.conUV ? 2 : 0);
    int stride = floats * (int)sizeof(float);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, stride, (void*)0);
    glNormalPointer(GL_FLOAT, stride, (void*)(3 * sizeof(float)));
    if (m.conColor) {
        glEnableClientState(GL_COLOR_ARRAY);
        glColorPointer(3, GL_FLOAT, stride, (void*)(6 * sizeof(float)));
    }
    if (m.conUV) {
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, stride, (void*)((m.conColor ? 9 : 6) * sizeof(float)));
    }
    if (m.tramos.empty()) {
        glDrawArrays(GL_TRIANGLES, 0, m.numVertices);
    } else {
        for (const Tramo& t : m.tramos) {
            textura(t.tex);
            glDrawArrays(GL_TRIANGLES, t.primero, t.cantidad);
        }
        textura(0);
    }
    if (m.conUV) glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    if (m.conColor) glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    contar(m.numVertices / 3);
}

void Renderizador::dibujarCaja(const AABB& c, const Vec3& color) {
    Vec3 ce = c.centro(), m = c.mitad();
    glPushMatrix();
    glTranslatef(ce.x, ce.y, ce.z);
    glScalef(m.x, m.y, m.z);
    glColor3f(color.x, color.y, color.z);
    dibujarCubo();
    glPopMatrix();
}

// ---------------------------------------------------------------------
//  Texturas: stb_image decodifica PNG/JPG; se reducen a "ladoMax" (box
//  filter) para no saturar la memoria de video y se generan mipmaps.
// ---------------------------------------------------------------------
GLuint Renderizador::subirTextura(const unsigned char* rgba, int w, int h, int ladoMax) {
    std::vector<unsigned char> buf(rgba, rgba + (size_t)w * h * 4);
    while (w > ladoMax || h > ladoMax) {                 // reducción a la mitad (promedio 2x2)
        int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        std::vector<unsigned char> r((size_t)nw * nh * 4);
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x)
                for (int c = 0; c < 4; ++c) {
                    int x0 = std::min(2 * x, w - 1), x1 = std::min(2 * x + 1, w - 1);
                    int y0 = std::min(2 * y, h - 1), y1 = std::min(2 * y + 1, h - 1);
                    int s = buf[((size_t)y0 * w + x0) * 4 + c] + buf[((size_t)y0 * w + x1) * 4 + c] +
                            buf[((size_t)y1 * w + x0) * 4 + c] + buf[((size_t)y1 * w + x1) * 4 + c];
                    r[((size_t)y * nw + x) * 4 + c] = (unsigned char)(s / 4);
                }
        buf.swap(r); w = nw; h = nh;
    }
#ifdef __EMSCRIPTEN__
    // WebGL 1: las texturas que no miden potencias de 2 no admiten mipmaps ni
    // repetición (se muestrean en negro): se reescalan a la potencia de 2 más cercana
    auto pot = [](int v) { int p = 1; while (p * 2 <= v) p *= 2; if (v - p > p / 2 && p * 2 <= 2048) p *= 2; return p; };
    if ((w & (w - 1)) || (h & (h - 1))) {
        int nw = pot(w), nh = pot(h);
        std::vector<unsigned char> r((size_t)nw * nh * 4);
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x) {
                float fx = (x + 0.5f) * w / nw - 0.5f, fy = (y + 0.5f) * h / nh - 0.5f;
                int x0 = std::max(0, std::min(w - 1, (int)std::floor(fx))), y0 = std::max(0, std::min(h - 1, (int)std::floor(fy)));
                int x1 = std::min(w - 1, x0 + 1), y1 = std::min(h - 1, y0 + 1);
                float u = std::max(0.0f, fx - x0), v = std::max(0.0f, fy - y0);
                for (int c = 0; c < 4; ++c) {
                    float a = buf[((size_t)y0 * w + x0) * 4 + c] * (1 - u) + buf[((size_t)y0 * w + x1) * 4 + c] * u;
                    float b = buf[((size_t)y1 * w + x0) * 4 + c] * (1 - u) + buf[((size_t)y1 * w + x1) * 4 + c] * u;
                    r[((size_t)y * nw + x) * 4 + c] = (unsigned char)(a * (1 - v) + b * v + 0.5f);
                }
            }
        buf.swap(r); w = nw; h = nh;
    }
#endif
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (GLEW_EXT_texture_filter_anisotropic) {
        float maxAniso = 1;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(8.0f, maxAniso));
    }
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
    if (glGenerateMipmap) glGenerateMipmap(GL_TEXTURE_2D);
    else glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// Para la versión web: el juego nunca usa más de ladoMax píxeles por lado, así
// que la imagen se guarda ya reducida, y en JPEG si no tiene transparencias.
void Renderizador::optimizarImagen(std::vector<unsigned char>& bytes, int ladoMax, int ladoAlfa) {
    if (bytes.empty()) return;
    int w, h, n;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &n, 4);
    if (!px) return;
    std::vector<unsigned char> buf(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    bool opaca = true;
    for (size_t i = 3; i < buf.size(); i += 4) if (buf[i] < 250) { opaca = false; break; }
    if (!opaca) ladoMax = std::min(ladoMax, ladoAlfa);  // follajes recortados: PNG, más pequeño
    while (w > ladoMax || h > ladoMax) {
        int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        std::vector<unsigned char> r((size_t)nw * nh * 4);
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x)
                for (int c = 0; c < 4; ++c) {
                    int x0 = std::min(2 * x, w - 1), x1 = std::min(2 * x + 1, w - 1);
                    int y0 = std::min(2 * y, h - 1), y1 = std::min(2 * y + 1, h - 1);
                    int s = buf[((size_t)y0 * w + x0) * 4 + c] + buf[((size_t)y0 * w + x1) * 4 + c] +
                            buf[((size_t)y1 * w + x0) * 4 + c] + buf[((size_t)y1 * w + x1) * 4 + c];
                    r[((size_t)y * nw + x) * 4 + c] = (unsigned char)(s / 4);
                }
        buf.swap(r); w = nw; h = nh;
    }
    std::vector<unsigned char> salida;
    auto escribir = [](void* ctx, void* datos, int tam) {
        auto* v = static_cast<std::vector<unsigned char>*>(ctx);
        v->insert(v->end(), (unsigned char*)datos, (unsigned char*)datos + tam);
    };
    if (opaca) {
        std::vector<unsigned char> rgb((size_t)w * h * 3);
        for (size_t i = 0, j = 0; i < buf.size(); i += 4, j += 3) { rgb[j] = buf[i]; rgb[j + 1] = buf[i + 1]; rgb[j + 2] = buf[i + 2]; }
        stbi_write_jpg_to_func(escribir, &salida, w, h, 3, rgb.data(), 88);
    } else {
        stbi_write_png_to_func(escribir, &salida, w, h, 4, buf.data(), w * 4);
    }
    std::printf("[Horno]   textura %dx%d %s: %zu -> %zu KB\n", w, h, opaca ? "JPEG" : "PNG", bytes.size() / 1024,
                (salida.empty() || salida.size() >= bytes.size() ? bytes.size() : salida.size()) / 1024);
    if (!salida.empty() && salida.size() < bytes.size()) bytes.swap(salida);
}

GLuint Renderizador::cargarTexturaMemoria(const unsigned char* datos, int bytes, int ladoMax) {
    int w = 0, h = 0, n = 0;
    stbi_set_flip_vertically_on_load(1);       // OpenGL: t = 0 en la fila inferior
    unsigned char* px = stbi_load_from_memory(datos, bytes, &w, &h, &n, 4);
    if (!px) { std::printf("[Textura] No se pudo decodificar: %s\n", stbi_failure_reason()); return 0; }
    GLuint t = subirTextura(px, w, h, ladoMax);
    stbi_image_free(px);
    return t;
}

GLuint Renderizador::cargarTextura(const std::string& ruta, int ladoMax) {
    int w = 0, h = 0, n = 0;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* px = stbi_load(ruta.c_str(), &w, &h, &n, 4);
    if (!px) { std::printf("[Textura] No se pudo cargar '%s': %s\n", ruta.c_str(), stbi_failure_reason()); return 0; }
    GLuint t = subirTextura(px, w, h, ladoMax);
    stbi_image_free(px);
    return t;
}

void Renderizador::textura(GLuint tex) {
    if (pasadaSombra) return;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(uConTextura, tex ? 1 : 0);
}

// Textura difusa / color base de un material de Assimp (embebida "*N" o en archivo)
#ifndef SIN_ASSIMP
// bytes: si no es nulo, recibe la imagen comprimida (para hornear el modelo)
static GLuint texturaMaterial(Renderizador& r, const aiScene* esc, const aiMaterial* mat, const std::string& carpeta,
                              std::vector<unsigned char>* bytes = nullptr) {
    aiString ruta;
    if (aiGetMaterialTexture(mat, aiTextureType_BASE_COLOR, 0, &ruta, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) != AI_SUCCESS &&
        aiGetMaterialTexture(mat, aiTextureType_DIFFUSE, 0, &ruta, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) != AI_SUCCESS)
        return 0;
    const char* p = ruta.C_Str();
    const aiTexture* emb = nullptr;
    if (p[0] == '*') {
        int k = std::atoi(p + 1);
        if (k >= 0 && k < (int)esc->mNumTextures) emb = esc->mTextures[k];
    } else {
        for (unsigned k = 0; k < esc->mNumTextures; ++k)
            if (std::strcmp(esc->mTextures[k]->mFilename.C_Str(), p) == 0) emb = esc->mTextures[k];
    }
    if (emb) {
        if (emb->mHeight == 0) {      // comprimida (PNG/JPG) en memoria
            const unsigned char* d = reinterpret_cast<const unsigned char*>(emb->pcData);
            if (bytes) bytes->assign(d, d + emb->mWidth);
            return r.cargarTexturaMemoria(d, (int)emb->mWidth);
        }
        std::vector<unsigned char> rgba((size_t)emb->mWidth * emb->mHeight * 4);
        for (size_t i = 0; i < (size_t)emb->mWidth * emb->mHeight; ++i) {
            rgba[i * 4] = emb->pcData[i].r; rgba[i * 4 + 1] = emb->pcData[i].g;
            rgba[i * 4 + 2] = emb->pcData[i].b; rgba[i * 4 + 3] = emb->pcData[i].a;
        }
        if (bytes) {                  // sin comprimir: se guarda como PNG
            int n = 0;
            unsigned char* png = stbi_write_png_to_mem(rgba.data(), (int)emb->mWidth * 4, (int)emb->mWidth, (int)emb->mHeight, 4, &n);
            if (png) { bytes->assign(png, png + n); STBIW_FREE(png); }
        }
        return r.subirTextura(rgba.data(), (int)emb->mWidth, (int)emb->mHeight);
    }
    if (bytes) leerArchivo(carpeta + "/" + p, *bytes);
    return r.cargarTextura(carpeta + "/" + p);
}
#endif

// ---------------------------------------------------------------------
//  Carga de modelos con Assimp (API en C, compatible con MinGW).
//  Cada modelo se normaliza a la caja [-1,1]³ para escalarlo con los
//  semiejes del cuerpo rígido. El color sale del material (Kd o color
//  base PBR) y, si el material tiene textura, se dibuja texturizado.
// ---------------------------------------------------------------------
int Renderizador::cargarModelo(const std::string& nombre, const std::string& ruta, float giroY, bool normalizarCaja) {
#ifdef SIN_ASSIMP
    // versión web: el modelo horneado (vértices ya normalizados, texturas comprimidas)
    Lector L;
    if (!L.abrir(rutaHorno(ruta)) || L.val<uint32_t>() != 0x444F4D53u) {     // "SMOD"
        std::printf("[Modelo] Falta el horneado de '%s'\n", ruta.c_str());
        return -1;
    }
    std::vector<float> d = L.vec<float>();
    Vec3 h = L.v3();
    bool hayTextura = L.val<uint8_t>() != 0;
    uint32_t nt = L.val<uint32_t>();
    std::vector<Tramo> tramos;
    for (uint32_t k = 0; k < nt && L.ok; ++k) {
        Tramo t; t.primero = L.val<int32_t>(); t.cantidad = L.val<int32_t>();
        std::vector<unsigned char> img = L.bytes();
        t.tex = img.empty() ? 0 : cargarTexturaMemoria(img.data(), (int)img.size());
        tramos.push_back(t);
    }
    if (!L.ok || d.empty()) { std::printf("[Modelo] Horneado dañado: %s\n", ruta.c_str()); return -1; }
    (void)giroY; (void)normalizarCaja;
    return registrarModelo(nombre, d, tramos, hayTextura, h);
#else
    const aiScene* esc = aiImportFile(ruta.c_str(),
        aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_PreTransformVertices);
    if (!esc || !esc->mNumMeshes) {
        std::printf("[Assimp] No se pudo cargar '%s': %s\n", ruta.c_str(), aiGetErrorString());
        return -1;
    }
    const std::string carpeta = std::filesystem::path(ruta).parent_path().string();
    const float cg = std::cos(giroY * PI_F / 180.0f), sg = std::sin(giroY * PI_F / 180.0f);
    // agrupa las mallas por material para dibujar cada textura en un tramo contiguo
    std::vector<float> d;
    std::vector<Tramo> tramos;
    std::vector<std::vector<unsigned char>> imagenes;     // por tramo (para hornear)
    bool hayTextura = false;
    Vec3 mn(1e9f, 1e9f, 1e9f), mx(-1e9f, -1e9f, -1e9f);
    for (unsigned mat = 0; mat < esc->mNumMaterials; ++mat) {
        int primero = (int)d.size() / 11;
        GLuint tex = 0;
        bool texCargada = false;
        std::vector<unsigned char> img;
        for (unsigned mi = 0; mi < esc->mNumMeshes; ++mi) {
            const aiMesh* me = esc->mMeshes[mi];
            if (me->mMaterialIndex != mat) continue;
            const aiMaterial* material = esc->mMaterials[mat];
            if (!texCargada) {
                tex = me->mTextureCoords[0] ? texturaMaterial(*this, esc, material, carpeta, g_carpetaHorno.empty() ? nullptr : &img) : 0;
                texCargada = true;
            }
            aiColor4D col(0.7f, 0.7f, 0.7f, 1.0f);
            if (aiGetMaterialColor(material, AI_MATKEY_BASE_COLOR, &col) != AI_SUCCESS)
                aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &col);
            if (tex) { col.r = std::min(1.0f, col.r); col.g = std::min(1.0f, col.g); col.b = std::min(1.0f, col.b); }
            for (unsigned f = 0; f < me->mNumFaces; ++f) {
                const aiFace& cara = me->mFaces[f];
                if (cara.mNumIndices != 3) continue;
                for (int k = 0; k < 3; ++k) {
                    unsigned i = cara.mIndices[k];
                    aiVector3D v = me->mVertices[i];
                    aiVector3D n = me->mNormals ? me->mNormals[i] : aiVector3D(0, 1, 0);
                    Vec3 vr(v.x * cg + v.z * sg, v.y, -v.x * sg + v.z * cg);
                    Vec3 nr(n.x * cg + n.z * sg, n.y, -n.x * sg + n.z * cg);
                    float u = 0, w = 0;
                    if (me->mTextureCoords[0]) { u = me->mTextureCoords[0][i].x; w = me->mTextureCoords[0][i].y; }
                    Vec3 c = me->mColors[0] ? Vec3(me->mColors[0][i].r, me->mColors[0][i].g, me->mColors[0][i].b) * 1.0f
                                            : Vec3(col.r, col.g, col.b);
                    if (me->mColors[0]) c = Vec3(c.x * col.r, c.y * col.g, c.z * col.b);
                    d.insert(d.end(), {vr.x, vr.y, vr.z, nr.x, nr.y, nr.z, c.x, c.y, c.z, u, w});
                    mn = Vec3(std::min(mn.x, vr.x), std::min(mn.y, vr.y), std::min(mn.z, vr.z));
                    mx = Vec3(std::max(mx.x, vr.x), std::max(mx.y, vr.y), std::max(mx.z, vr.z));
                }
            }
        }
        int cantidad = (int)d.size() / 11 - primero;
        if (cantidad > 0) { tramos.push_back({primero, cantidad, tex}); imagenes.push_back(tex ? img : std::vector<unsigned char>()); if (tex) hayTextura = true; }
    }
    aiReleaseImport(esc);
    if (d.empty()) return -1;
    Vec3 c = (mn + mx) * 0.5f, h = (mx - mn) * 0.5f;
    h = Vec3(std::max(h.x, 1e-4f), std::max(h.y, 1e-4f), std::max(h.z, 1e-4f));
    for (size_t i = 0; normalizarCaja && i < d.size(); i += 11) {
        d[i]     = (d[i]     - c.x) / h.x;
        d[i + 1] = (d[i + 1] - c.y) / h.y;
        d[i + 2] = (d[i + 2] - c.z) / h.z;
        // la escala no uniforme deforma las normales: n' = (n.x/h.x, n.y/h.y, n.z/h.z) normalizada
        Vec3 n = normalizar(Vec3(d[i + 3] * h.x, d[i + 4] * h.y, d[i + 5] * h.z));
        d[i + 3] = n.x; d[i + 4] = n.y; d[i + 5] = n.z;
    }
    if (!g_carpetaHorno.empty()) {                    // hornear para la versión web
        Escritor E;
        E.val<uint32_t>(0x444F4D53u);
        E.vec(d); E.v3(h); E.val<uint8_t>(hayTextura ? 1 : 0);
        E.val<uint32_t>((uint32_t)tramos.size());
        for (size_t k = 0; k < tramos.size(); ++k) {
            E.val<int32_t>(tramos[k].primero); E.val<int32_t>(tramos[k].cantidad);
            optimizarImagen(imagenes[k]);
            E.bytes(imagenes[k].data(), imagenes[k].size());
        }
        E.guardar(rutaHorno(ruta));
    }
    return registrarModelo(nombre, d, tramos, hayTextura, h);
#endif
}

int Renderizador::registrarModelo(const std::string& nombre, const std::vector<float>& d, const std::vector<Tramo>& tramos,
                                  bool hayTextura, const Vec3& h) {
    Malla m = subirMalla(d, true, true);
    if (hayTextura) m.tramos = tramos;
    m.mitadOriginal = h;
    modelos.push_back(m);
    nombres.push_back(nombre);
    std::printf("[Modelo] '%s' cargado: %d triángulos%s, tamaño %.2fx%.2fx%.2f m\n",
                nombre.c_str(), m.numVertices / 3, hayTextura ? " (texturizado)" : "", 2 * h.x, 2 * h.y, 2 * h.z);
    return (int)modelos.size() - 1;
}

#ifndef SIN_ASSIMP
// Recorre los nodos de Assimp: cada objeto OBJ ("o cuerpo", "o brazo_i"...) es un nodo
static void recogerNodo(const aiScene* esc, const aiNode* nodo, const std::string& heredado,
                        std::vector<std::string>& nombres, std::vector<std::vector<float>>& datos) {
    std::string nombre = heredado;
    if (nodo != esc->mRootNode && nodo->mName.length > 0) nombre = nodo->mName.C_Str();
    if (nodo->mNumMeshes > 0) {
        size_t k = 0;
        while (k < nombres.size() && nombres[k] != nombre) ++k;
        if (k == nombres.size()) { nombres.push_back(nombre); datos.emplace_back(); }
        std::vector<float>& d = datos[k];
        for (unsigned m = 0; m < nodo->mNumMeshes; ++m) {
            const aiMesh* me = esc->mMeshes[nodo->mMeshes[m]];
            aiColor4D col(0.7f, 0.7f, 0.7f, 1.0f);
            aiGetMaterialColor(esc->mMaterials[me->mMaterialIndex], AI_MATKEY_COLOR_DIFFUSE, &col);
            for (unsigned f = 0; f < me->mNumFaces; ++f) {
                const aiFace& cara = me->mFaces[f];
                if (cara.mNumIndices != 3) continue;
                for (int q = 0; q < 3; ++q) {
                    unsigned i = cara.mIndices[q];
                    const aiVector3D& v = me->mVertices[i];
                    aiVector3D n = me->mNormals ? me->mNormals[i] : aiVector3D(0, 1, 0);
                    d.insert(d.end(), {v.x, v.y, v.z, n.x, n.y, n.z, col.r, col.g, col.b});
                }
            }
        }
    }
    for (unsigned c = 0; c < nodo->mNumChildren; ++c) recogerNodo(esc, nodo->mChildren[c], nombre, nombres, datos);
}

#endif

bool Renderizador::cargarPartes(const std::string& ruta, std::vector<ParteModelo>& partes) {
    partes.clear();
#ifdef SIN_ASSIMP
    (void)ruta;
    return false;
#else
    const aiScene* esc = aiImportFile(ruta.c_str(), aiProcess_Triangulate);
    if (!esc || !esc->mRootNode) {
        std::printf("[Assimp] No se pudo cargar '%s': %s\n", ruta.c_str(), aiGetErrorString());
        return false;
    }
    std::vector<std::string> nombres;
    std::vector<std::vector<float>> datos;
    recogerNodo(esc, esc->mRootNode, "", nombres, datos);
    aiReleaseImport(esc);
    for (size_t k = 0; k < nombres.size(); ++k) {
        Malla m = subirMalla(datos[k], true);
        m.minY = 1e9f;
        for (size_t i = 1; i < datos[k].size(); i += 9) m.minY = std::min(m.minY, datos[k][i]);
        partes.push_back({nombres[k], m});
    }
    return !partes.empty();
#endif
}

void geoCilindro(float r0, float r1, float alto, int lados) {
    const float inclin = (r0 - r1) / std::max(1e-4f, alto);          // la normal se inclina en un cono
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= lados; ++i) {
        float a = i * 2.0f * PI_F / lados, c = std::cos(a), s = std::sin(a);
        Vec3 n = normalizar(Vec3(c, s, inclin));
        glNormal3f(n.x, n.y, n.z);
        glVertex3f(c * r0, s * r0, 0);
        glVertex3f(c * r1, s * r1, alto);
    }
    glEnd();
}

void geoDisco(float r, int lados) {
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(0, 0, 1);
    glVertex3f(0, 0, 0);
    for (int i = 0; i <= lados; ++i) {
        float a = i * 2.0f * PI_F / lados;
        glVertex3f(std::cos(a) * r, std::sin(a) * r, 0);
    }
    glEnd();
}

void geoEsfera(float r, int lados, int pisos) {
    for (int j = 0; j < pisos; ++j) {
        float t0 = PI_F * j / pisos, t1 = PI_F * (j + 1) / pisos;
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= lados; ++i) {
            float a = i * 2.0f * PI_F / lados;
            for (float t : {t0, t1}) {
                Vec3 n(std::sin(t) * std::cos(a), std::sin(t) * std::sin(a), std::cos(t));
                glNormal3f(n.x, n.y, n.z);
                glVertex3f(n.x * r, n.y * r, n.z * r);
            }
        }
        glEnd();
    }
}

// Captura en BMP de 24 bits (sin librerías adicionales)
bool guardarBMP(const std::string& ruta, int w, int h) {
    int fila = (w * 3 + 3) & ~3;
    std::vector<unsigned char> px(fila * h);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) std::swap(px[y * fila + x * 3], px[y * fila + x * 3 + 2]);   // RGB → BGR
    FILE* f = std::fopen(ruta.c_str(), "wb");
    if (!f) return false;
    unsigned char cab[54] = {'B', 'M'};
    auto u32 = [&](int o, unsigned v) { for (int i = 0; i < 4; ++i) cab[o + i] = (v >> (8 * i)) & 0xFF; };
    u32(2, 54 + fila * h); u32(10, 54); u32(14, 40); u32(18, w); u32(22, h);
    cab[26] = 1; cab[28] = 24; u32(34, fila * h);
    std::fwrite(cab, 1, 54, f);
    std::fwrite(px.data(), 1, px.size(), f);
    std::fclose(f);
    return true;
}

bool guardarPNG(const std::string& ruta, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    stbi_flip_vertically_on_write(1);              // OpenGL entrega la fila inferior primero
    return stbi_write_png(ruta.c_str(), w, h, 3, px.data(), w * 3) != 0;
}

int Renderizador::modelo(const std::string& nombre) const {
    for (size_t i = 0; i < nombres.size(); ++i) if (nombres[i] == nombre) return (int)i;
    return -1;
}

void Renderizador::usarShader(bool si) { glUseProgram(si ? (pasadaSombra ? progSombra : programa) : 0); }

void Renderizador::fijarVista(const float* mv) {
    for (int i = 0; i < 16; ++i) vista[i] = mv[i];
    // inversa de una transformación rígida: [R t]⁻¹ = [Rᵀ  -Rᵀt]
    float inv[16];
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) inv[c * 4 + r] = mv[r * 4 + c];
    for (int r = 0; r < 3; ++r)
        inv[12 + r] = -(inv[0 * 4 + r] * mv[12] + inv[1 * 4 + r] * mv[13] + inv[2 * 4 + r] * mv[14]);
    inv[3] = inv[7] = inv[11] = 0; inv[15] = 1;
    glUniformMatrix4fv(uInvVista, 1, GL_FALSE, inv);
}

void Renderizador::fijarLuces(const std::vector<Luz>& luces, const Vec3& solDir, const Vec3& solColor, const Vec3& ambiente) {
    float pos[MAX_LUCES * 3], col[MAX_LUCES * 3];
    int n = std::min((int)luces.size(), MAX_LUCES);
    for (int i = 0; i < n; ++i) {
        const Vec3& p = luces[i].pos;      // a espacio de cámara: V·p
        pos[i * 3 + 0] = vista[0] * p.x + vista[4] * p.y + vista[8]  * p.z + vista[12];
        pos[i * 3 + 1] = vista[1] * p.x + vista[5] * p.y + vista[9]  * p.z + vista[13];
        pos[i * 3 + 2] = vista[2] * p.x + vista[6] * p.y + vista[10] * p.z + vista[14];
        col[i * 3 + 0] = luces[i].color.x; col[i * 3 + 1] = luces[i].color.y; col[i * 3 + 2] = luces[i].color.z;
    }
    glUniform1i(uNumLuces, n);
    if (n > 0) {
        glUniform3fv(uLuzPos, n, pos);
        glUniform3fv(uLuzCol, n, col);
    }
    Vec3 d(vista[0] * solDir.x + vista[4] * solDir.y + vista[8]  * solDir.z,
           vista[1] * solDir.x + vista[5] * solDir.y + vista[9]  * solDir.z,
           vista[2] * solDir.x + vista[6] * solDir.y + vista[10] * solDir.z);
    glUniform3f(uSolDir, d.x, d.y, d.z);
    glUniform3f(uSolCol, solColor.x, solColor.y, solColor.z);
    glUniform3f(uAmbiente, ambiente.x, ambiente.y, ambiente.z);
}

void Renderizador::emisivo(float e) { if (!pasadaSombra) glUniform1f(uEmisivo, e); }
void Renderizador::interior(const AABB& a, float fraccionSol) {
    if (pasadaSombra) return;
    glUniform4f(uInterior, a.min.x, a.min.z, a.max.x, a.max.z);
    glUniform1f(uSolInterior, fraccionSol);
}
void Renderizador::patron(int p) { if (!pasadaSombra) glUniform1i(uPatron, p); }
void Renderizador::alfa(float a) { if (!pasadaSombra) glUniform1f(uAlfa, a); }
void Renderizador::brillo(float b) { if (!pasadaSombra) glUniform1f(uBrillo, b); }
void Renderizador::polvo(float p, const Vec3& c) {
    if (pasadaSombra) return;
    glUniform1f(uPolvo, p); glUniform3f(uColorPolvo, c.x, c.y, c.z);
}

// ---------------------------------------------------------------------
//  Sombras: mapa de profundidad desde el sol (proyección ortográfica)
// ---------------------------------------------------------------------
static const char* VERT_SOMBRA = "void main() { gl_Position = ftransform(); }\n";
static const char* FRAG_SOMBRA = "void main() { gl_FragColor = vec4(1.0); }\n";

bool Renderizador::iniciarSombras(int tam) {
#ifdef __EMSCRIPTEN__
    (void)tam;
    return false;                               // WebGL 1: sin mapa de sombras (luzSol() = 1)
#endif
    if (!GLEW_VERSION_3_0 && !GLEW_ARB_framebuffer_object) return false;
    tamSombra = tam;
    glGenTextures(1, &texSombra);
    glBindTexture(GL_TEXTURE_2D, texSombra);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, tam, tam, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &fboSombra);
    glBindFramebuffer(GL_FRAMEBUFFER, fboSombra);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texSombra, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    GLuint vs = compilar(GL_VERTEX_SHADER, VERT_SOMBRA), fs = compilar(GL_FRAGMENT_SHADER, FRAG_SOMBRA);
    progSombra = glCreateProgram();
    glAttachShader(progSombra, vs); glAttachShader(progSombra, fs);
    glLinkProgram(progSombra);
    glDeleteShader(vs); glDeleteShader(fs);
    if (!ok) { std::printf("[Render] Sombras no disponibles (FBO incompleto)\n"); glDeleteFramebuffers(1, &fboSombra); fboSombra = 0; }
    else std::printf("[Render] Sombras del sol: mapa de %dx%d con PCF\n", tam, tam);
    return ok;
}

void Renderizador::comenzarSombra(const Vec3& centro, const Vec3& dirSol, float radio) {
    if (!fboSombra) return;
    Vec3 ojo = centro - dirSol * 60.0f;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-radio, radio, -radio, radio, 1.0, 140.0);
    float P[16];
    glGetFloatv(GL_PROJECTION_MATRIX, P);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(ojo.x, ojo.y, ojo.z, centro.x, centro.y, centro.z, 0, 0, 1);
    float V[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, V);
    // matSombra = B · P · V   (B lleva de [-1,1] a [0,1])
    float PV[16];
    for (int c = 0; c < 4; ++c)
        for (int f = 0; f < 4; ++f) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += P[k * 4 + f] * V[c * 4 + k];
            PV[c * 4 + f] = s;
        }
    for (int c = 0; c < 4; ++c)
        for (int f = 0; f < 4; ++f)
            matSombra[c * 4 + f] = f < 3 ? 0.5f * PV[c * 4 + f] + 0.5f * PV[c * 4 + 3] : PV[c * 4 + 3];
    glBindFramebuffer(GL_FRAMEBUFFER, fboSombra);
    glViewport(0, 0, tamSombra, tamSombra);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);
    pasadaSombra = true;
    glUseProgram(progSombra);
}

void Renderizador::terminarSombra(int w, int h) {
    if (!fboSombra) return;
    pasadaSombra = false;
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glUseProgram(0);
}

void Renderizador::aplicarSombra(bool activa) {
    glUniform1i(uUsarSombra, activa && fboSombra ? 1 : 0);
    if (!activa || !fboSombra) return;
    glUniformMatrix4fv(uMatSombra, 1, GL_FALSE, matSombra);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, texSombra);
    glUniform1i(uSombra, 1);
    glActiveTexture(GL_TEXTURE0);
}
