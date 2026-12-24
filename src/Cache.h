// =====================================================================
//  Cache.h — Modelos "horneados": formato binario propio
//
//  La versión de escritorio carga los GLB con Assimp y, con --hornear,
//  guarda el resultado ya procesado (vértices, texturas comprimidas,
//  esqueleto y clips) en <carpeta>/<ruta>.cache. La versión web (sin
//  Assimp) lee solo esos archivos: el modelo queda idéntico en ambas.
// =====================================================================
#pragma once
#include "Matematica.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Carpeta donde se escriben los modelos horneados (vacía = no se hornea)
extern std::string g_carpetaHorno;
std::string rutaHorno(const std::string& ruta);        // g_carpetaHorno + "/" + ruta + ".cache"
bool leerArchivo(const std::string& ruta, std::vector<unsigned char>& datos);

class Escritor {
public:
    std::vector<unsigned char> b;
    template <typename T> void val(const T& v) { const unsigned char* p = (const unsigned char*)&v; b.insert(b.end(), p, p + sizeof(T)); }
    void bytes(const void* p, size_t n) { val<uint32_t>((uint32_t)n); const unsigned char* c = (const unsigned char*)p; b.insert(b.end(), c, c + n); }
    void str(const std::string& s) { bytes(s.data(), s.size()); }
    template <typename T> void vec(const std::vector<T>& v) { val<uint32_t>((uint32_t)v.size()); if (!v.empty()) { const unsigned char* p = (const unsigned char*)v.data(); b.insert(b.end(), p, p + v.size() * sizeof(T)); } }
    void v3(const Vec3& v) { val(v.x); val(v.y); val(v.z); }
    void q(const Quat& v) { val(v.w); val(v.x); val(v.y); val(v.z); }
    void m4(const Mat4& m) { for (float f : m.m) val(f); }
    bool guardar(const std::string& ruta) const;
};

class Lector {
public:
    std::vector<unsigned char> b;
    size_t p = 0;
    bool ok = true;
    bool abrir(const std::string& ruta) { p = 0; ok = leerArchivo(ruta, b); return ok; }
    template <typename T> T val() { T v{}; if (p + sizeof(T) > b.size()) { ok = false; return v; } std::memcpy(&v, &b[p], sizeof(T)); p += sizeof(T); return v; }
    std::vector<unsigned char> bytes() {
        uint32_t n = val<uint32_t>();
        if (!ok || p + n > b.size()) { ok = false; return {}; }
        std::vector<unsigned char> r(b.begin() + p, b.begin() + p + n); p += n; return r;
    }
    std::string str() { auto v = bytes(); return std::string(v.begin(), v.end()); }
    template <typename T> std::vector<T> vec() {
        uint32_t n = val<uint32_t>();
        std::vector<T> v;
        if (!ok || p + (size_t)n * sizeof(T) > b.size()) { ok = !n; return v; }
        v.resize(n);
        if (n) std::memcpy(v.data(), &b[p], (size_t)n * sizeof(T));
        p += (size_t)n * sizeof(T);
        return v;
    }
    Vec3 v3() { Vec3 v; v.x = val<float>(); v.y = val<float>(); v.z = val<float>(); return v; }
    Quat q() { Quat v; v.w = val<float>(); v.x = val<float>(); v.y = val<float>(); v.z = val<float>(); return v; }
    Mat4 m4() { Mat4 m; for (float& f : m.m) f = val<float>(); return m; }
};
