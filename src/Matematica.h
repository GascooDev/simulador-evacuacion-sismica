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

// ---------------- Cuaterniones y matrices 4x4 (animación esquelética) ----------------
struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
    Quat() {}
    Quat(float w_, float x_, float y_, float z_) : w(w_), x(x_), y(y_), z(z_) {}
};
inline Quat normalizar(const Quat& q) {
    float l = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return l > 1e-8f ? Quat(q.w / l, q.x / l, q.y / l, q.z / l) : Quat();
}
// Interpolación esférica (camino corto)
inline Quat slerp(Quat a, Quat b, float t) {
    float c = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (c < 0) { b = Quat(-b.w, -b.x, -b.y, -b.z); c = -c; }
    if (c > 0.9995f)
        return normalizar(Quat(a.w + (b.w - a.w) * t, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t));
    float th = std::acos(c), s = std::sin(th);
    float ka = std::sin((1 - t) * th) / s, kb = std::sin(t * th) / s;
    return Quat(a.w * ka + b.w * kb, a.x * ka + b.x * kb, a.y * ka + b.y * kb, a.z * ka + b.z * kb);
}

// Matriz 4x4 en orden de columnas (como OpenGL): m[columna*4 + fila]
struct Mat4 {
    float m[16];
    Mat4() { for (int i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f; }
    static Mat4 trs(const Vec3& t, const Quat& q, const Vec3& s) {
        Mat4 r;
        float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        r.m[0] = (1 - 2 * (yy + zz)) * s.x; r.m[1] = 2 * (xy + wz) * s.x;       r.m[2] = 2 * (xz - wy) * s.x;       r.m[3] = 0;
        r.m[4] = 2 * (xy - wz) * s.y;       r.m[5] = (1 - 2 * (xx + zz)) * s.y; r.m[6] = 2 * (yz + wx) * s.y;       r.m[7] = 0;
        r.m[8] = 2 * (xz + wy) * s.z;       r.m[9] = 2 * (yz - wx) * s.z;       r.m[10] = (1 - 2 * (xx + yy)) * s.z; r.m[11] = 0;
        r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; r.m[15] = 1;
        return r;
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int f = 0; f < 4; ++f) {
                float s = 0;
                for (int k = 0; k < 4; ++k) s += m[k * 4 + f] * b.m[c * 4 + k];
                r.m[c * 4 + f] = s;
            }
        return r;
    }
    Vec3 punto(const Vec3& p) const { return Vec3(m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13], m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]); }
    Vec3 vector(const Vec3& v) const { return Vec3(m[0] * v.x + m[4] * v.y + m[8] * v.z, m[1] * v.x + m[5] * v.y + m[9] * v.z, m[2] * v.x + m[6] * v.y + m[10] * v.z); }
};
