// =====================================================================
//  Matematica.h — Vectores, cajas envolventes (AABB) y números aleatorios
//  Simulador de evacuación sísmica 3D — Computación Gráfica Avanzada (UNT)
// =====================================================================
#pragma once
#include <cmath>
#include <random>
#include <algorithm>

const float PI_F  = 3.14159265358979f;
const float GRAV  = 9.81f;               // aceleración de la gravedad (m/s²)

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() {}
    Vec3(float a, float b, float c) : x(a), y(b), z(c) {}
    Vec3 operator+(const Vec3& o) const { return Vec3(x + o.x, y + o.y, z + o.z); }
    Vec3 operator-(const Vec3& o) const { return Vec3(x - o.x, y - o.y, z - o.z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }
    Vec3 operator/(float s) const { return Vec3(x / s, y / s, z / s); }
    Vec3 operator-() const { return Vec3(-x, -y, -z); }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};

inline float punto(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3  cruz(const Vec3& a, const Vec3& b) {
    return Vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
inline float longitud(const Vec3& v) { return std::sqrt(punto(v, v)); }
inline float longitudXZ(const Vec3& v) { return std::sqrt(v.x * v.x + v.z * v.z); }
inline Vec3  normalizar(const Vec3& v) { float l = longitud(v); return l > 1e-6f ? v / l : Vec3(); }
inline float distanciaXZ(const Vec3& a, const Vec3& b) { return longitudXZ(a - b); }
inline float limitar(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float mezclar(float a, float b, float t) { return a + (b - a) * t; }
inline float signo(float v) { return v < 0 ? -1.0f : 1.0f; }

// Caja envolvente alineada a los ejes (Axis-Aligned Bounding Box)
struct AABB {
    Vec3 min, max;
    AABB() {}
    AABB(const Vec3& a, const Vec3& b) : min(a), max(b) {}
    static AABB desdeCentro(const Vec3& c, const Vec3& mitad) { return AABB(c - mitad, c + mitad); }
    Vec3 centro() const { return (min + max) * 0.5f; }
    Vec3 mitad() const { return (max - min) * 0.5f; }
    bool intersecta(const AABB& o) const {
        return min.x < o.max.x && max.x > o.min.x &&
               min.y < o.max.y && max.y > o.min.y &&
               min.z < o.max.z && max.z > o.min.z;
    }
    bool contieneXZ(const Vec3& p) const {
        return p.x >= min.x && p.x <= max.x && p.z >= min.z && p.z <= max.z;
    }
    AABB inflado(float r) const { return AABB(min - Vec3(r, r, r), max + Vec3(r, r, r)); }
};

// ---------------- Números aleatorios (reproducibles con semilla) ----------------
inline std::mt19937& generador() { static std::mt19937 g(2026); return g; }
inline void  fijarSemilla(unsigned s) { generador().seed(s); }
inline float aleatorio(float a, float b) { std::uniform_real_distribution<float> d(a, b); return d(generador()); }
inline int   aleatorioEntero(int a, int b) { std::uniform_int_distribution<int> d(a, b); return d(generador()); }
