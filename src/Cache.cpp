// =====================================================================
//  Cache.cpp — Lectura y escritura de modelos horneados
// =====================================================================
#include "Cache.h"
#include <filesystem>
#include <fstream>

std::string g_carpetaHorno;

std::string rutaHorno(const std::string& ruta) {
    return (g_carpetaHorno.empty() ? std::string(".") : g_carpetaHorno) + "/" + ruta + ".cache";
}

bool leerArchivo(const std::string& ruta, std::vector<unsigned char>& datos) {
    std::ifstream f(ruta, std::ios::binary);
    if (!f) return false;
    datos.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool Escritor::guardar(const std::string& ruta) const {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(ruta).parent_path(), ec);
    std::ofstream f(ruta, std::ios::binary);
    if (!f) { std::printf("[Horno] No se pudo escribir %s\n", ruta.c_str()); return false; }
    f.write((const char*)b.data(), (std::streamsize)b.size());
    std::printf("[Horno] %s (%.1f MB)\n", ruta.c_str(), b.size() / 1048576.0);
    return true;
}
