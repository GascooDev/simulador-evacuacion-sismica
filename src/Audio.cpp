// =====================================================================
//  Audio.cpp — Síntesis de sonido en el callback de SDL2
// =====================================================================
#include "Audio.h"
#include <SDL2/SDL.h>
#include <cmath>
#include <cstdio>
#include <algorithm>

static const float DOS_PI = 6.28318530718f;

bool Audio::iniciar() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        std::printf("[Audio] SDL_Init(AUDIO) falló: %s (se continúa sin sonido)\n", SDL_GetError());
        return false;
    }
    SDL_AudioSpec deseado, obtenido;
    SDL_zero(deseado);
    deseado.freq = 44100;
    deseado.format = AUDIO_F32SYS;
    deseado.channels = 1;
    deseado.samples = 1024;
    deseado.callback = &Audio::callback;
    deseado.userdata = this;
    dispositivo = SDL_OpenAudioDevice(nullptr, 0, &deseado, &obtenido, 0);
    if (!dispositivo) {
        std::printf("[Audio] No se pudo abrir el dispositivo: %s (se continúa sin sonido)\n", SDL_GetError());
        return false;
    }
    frecuencia = obtenido.freq;
    SDL_PauseAudioDevice(dispositivo, 0);
    std::printf("[Audio] SDL2 listo: %d Hz\n", frecuencia);
    return true;
}

void Audio::cerrar() {
    if (dispositivo) SDL_CloseAudioDevice(dispositivo);
    dispositivo = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

float Audio::ruido() {
    semillaRuido = semillaRuido * 1664525u + 1013904223u;
    return ((semillaRuido >> 9) & 0x7FFF) / 16383.5f - 1.0f;
}

void Audio::agregarVoz(int tipo, float amp, float dur, float frec) {
    if (!dispositivo) return;
    SDL_LockAudioDevice(dispositivo);
    int libre = 0;
    for (int i = 0; i < MAX_VOCES; ++i) if (!voces[i].viva) { libre = i; break; }
    voces[libre] = {tipo, 0, dur, amp, 0, 0, frec, true};
    SDL_UnlockAudioDevice(dispositivo);
}

void Audio::impacto(float fuerza, bool fuerte) {
    fuerza = std::min(1.0f, std::max(0.05f, fuerza));
    agregarVoz(fuerte ? 1 : 0, fuerza, fuerte ? 0.9f : 0.25f, fuerte ? 55.0f : 140.0f + 120.0f * fuerza);
}

void Audio::vidrio(float fuerza) {
    agregarVoz(2, std::min(1.0f, fuerza), 0.8f, 3200.0f);
}

void Audio::callback(void* datos, unsigned char* flujo, int bytes) {
    static_cast<Audio*>(datos)->mezclar(reinterpret_cast<float*>(flujo), bytes / (int)sizeof(float));
}

void Audio::mezclar(float* out, int n) {
    const float dt = 1.0f / frecuencia;
    const float objetivo = objetivoRetumbo.load();
    const bool sirena = alarmaActiva.load();
    const float vol = volumenGeneral.load();
    for (int k = 0; k < n; ++k) {
        float s = 0;
        // ---- retumbo: ruido marrón (integrado) + subgrave modulado ----
        retumboActual += (objetivo - retumboActual) * 0.00015f;
        if (retumboActual > 0.001f) {
            marron = marron * 0.997f + ruido() * 0.06f;
            lp1 += (marron - lp1) * 0.02f;
            lp2 += (lp1 - lp2) * 0.02f;
            faseSub += DOS_PI * 38.0f * dt;
            if (faseSub > DOS_PI) faseSub -= DOS_PI;
            float mod = 0.6f + 0.4f * std::sin(faseSub * 0.11f);
            s += retumboActual * (lp2 * 2.6f + 0.22f * std::sin(faseSub) * mod);
        }
        // ---- sirena de alerta sísmica: barrido 650–1050 Hz ----
        if (sirena) {
            tSirena += dt;
            float f = 850.0f + 200.0f * std::sin(DOS_PI * 0.9f * tSirena);
            faseSirena += DOS_PI * f * dt;
            if (faseSirena > DOS_PI) faseSirena -= DOS_PI;
            s += 0.16f * std::tanh(2.5f * std::sin(faseSirena));
        } else tSirena = 0;
        // ---- voces: impactos y vidrios ----
        for (auto& v : voces) {
            if (!v.viva) continue;
            float env = std::exp(-v.t * (v.tipo == 1 ? 4.5f : v.tipo == 2 ? 6.0f : 18.0f));
            float x = 0;
            if (v.tipo == 2) {                  // vidrio: ruido agudo + tintineos
                float r = ruido();
                v.lp += (r - v.lp) * 0.6f;
                v.fase += DOS_PI * (v.frec + 900.0f * std::sin(v.t * 37.0f)) * dt;
                x = (r - v.lp) * 0.8f + 0.25f * std::sin(v.fase) * std::exp(-v.t * 3.0f);
            } else {                            // impacto: golpe grave + ruido filtrado
                float r = ruido();
                v.lp += (r - v.lp) * (v.tipo == 1 ? 0.04f : 0.15f);
                v.fase += DOS_PI * v.frec * (1.0f - 0.4f * v.t) * dt;
                x = v.lp * 2.0f + 0.6f * std::sin(v.fase);
            }
            s += x * env * v.amp * 0.55f;
            v.t += dt;
            if (v.t > v.dur) v.viva = false;
        }
        out[k] = std::max(-1.0f, std::min(1.0f, s * vol));
    }
}
