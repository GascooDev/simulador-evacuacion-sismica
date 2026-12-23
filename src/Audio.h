// =====================================================================
//  Audio.h — Sonido procedural con SDL2 (sin archivos externos)
//  · Retumbo del sismo (ruido marrón filtrado, sigue a la intensidad)
//  · Alarma tipo SASPe (sirena de dos tonos)
//  · Impactos de objetos, rotura de vidrios y caída de luminarias
// =====================================================================
#pragma once
#include <atomic>

class Audio {
public:
    bool iniciar();
    void cerrar();
    void retumbo(float intensidad) { objetivoRetumbo = intensidad; }
    void alarma(bool activa) { alarmaActiva = activa; }
    void impacto(float fuerza, bool fuerte);
    void vidrio(float fuerza);
    void volumen(float v) { volumenGeneral = v; }
    bool activo() const { return dispositivo != 0; }

private:
    static void callback(void* datos, unsigned char* flujo, int bytes);
    void mezclar(float* salida, int n);
    unsigned dispositivo = 0;
    int frecuencia = 44100;
    std::atomic<float> objetivoRetumbo{0}, volumenGeneral{0.8f};
    std::atomic<bool> alarmaActiva{false};
    // estado del sintetizador (solo lo toca el hilo de audio, salvo las voces)
    float retumboActual = 0, marron = 0, lp1 = 0, lp2 = 0, faseSub = 0, faseSirena = 0, tSirena = 0;
    unsigned semillaRuido = 12345;
    struct Voz { int tipo; float t, dur, amp, lp, fase, frec; bool viva; };
    static const int MAX_VOCES = 24;
    Voz voces[MAX_VOCES] = {};
    float ruido();
    void agregarVoz(int tipo, float amp, float dur, float frec);
};
