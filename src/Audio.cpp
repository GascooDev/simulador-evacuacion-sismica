// =====================================================================
//  Audio.cpp — Síntesis estéreo en el callback de SDL2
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
    deseado.channels = 2;
    deseado.samples = 1024;
    deseado.callback = &Audio::callback;
    deseado.userdata = this;
    dispositivo = SDL_OpenAudioDevice(nullptr, 0, &deseado, &obtenido, 0);
    if (!dispositivo) {
        std::printf("[Audio] No se pudo abrir el dispositivo: %s (se continúa sin sonido)\n", SDL_GetError());
        return false;
    }
    frecuencia = obtenido.freq;
    // retardos de la reverberación (primos, distintos por canal → imagen estéreo amplia)
    const int peines[2][NC] = {{1557, 1617, 1491, 1422}, {1580, 1640, 1514, 1445}};
    const int pasas[2][NA] = {{225, 556}, {248, 579}};
    float k = frecuencia / 44100.0f;
    for (int c = 0; c < 2; ++c) {
        for (int i = 0; i < NC; ++i) {
            largoPeine[c][i] = std::max(16, (int)(peines[c][i] * k));
            peine[c][i] = new float[largoPeine[c][i]]();
        }
        for (int i = 0; i < NA; ++i) {
            largoPasa[c][i] = std::max(8, (int)(pasas[c][i] * k));
            pasa[c][i] = new float[largoPasa[c][i]]();
        }
    }
    SDL_PauseAudioDevice(dispositivo, 0);
    std::printf("[Audio] SDL2 listo: %d Hz estéreo, reverberación de Schroeder\n", frecuencia);
    return true;
}

void Audio::cerrar() {
    if (dispositivo) SDL_CloseAudioDevice(dispositivo);
    dispositivo = 0;
    for (int c = 0; c < 2; ++c) {
        for (int i = 0; i < NC; ++i) { delete[] peine[c][i]; peine[c][i] = nullptr; }
        for (int i = 0; i < NA; ++i) { delete[] pasa[c][i]; pasa[c][i] = nullptr; }
    }
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

float Audio::ruido() {
    semillaRuido = semillaRuido * 1664525u + 1013904223u;
    return ((semillaRuido >> 9) & 0x7FFF) / 16383.5f - 1.0f;
}

void Audio::agregarVoz(int tipo, float amp, float dur, float frec, float pan) {
    if (!dispositivo || amp < 0.01f) return;
    SDL_LockAudioDevice(dispositivo);
    int libre = -1, masVieja = 0;
    for (int i = 0; i < MAX_VOCES; ++i) {
        if (!voces[i].viva) { libre = i; break; }
        if (voces[i].t / voces[i].dur > voces[masVieja].t / voces[masVieja].dur) masVieja = i;
    }
    if (libre < 0) libre = masVieja;               // roba la voz más avanzada
    voces[libre] = {tipo, 0, dur, amp, std::max(-1.0f, std::min(1.0f, pan)), 0, 0, 0, frec, 0, 0, true};
    SDL_UnlockAudioDevice(dispositivo);
}

void Audio::impacto(float f, bool fuerte, float pan) {
    f = std::min(1.0f, std::max(0.03f, f));
    agregarVoz(fuerte ? V_IMPACTO_FUERTE : V_IMPACTO, f, fuerte ? 0.9f : 0.25f, fuerte ? 55.0f : 140.0f + 120.0f * f, pan);
}
void Audio::vidrio(float f, float pan)   { agregarVoz(V_VIDRIO, std::min(1.0f, f), 1.1f, 3200.0f, pan); }
void Audio::crujido(float f, float pan)  { agregarVoz(V_CRUJIDO, std::min(1.0f, f), 0.5f + 0.7f * (ruido() * 0.5f + 0.5f), 90.0f + 140.0f * (ruido() * 0.5f + 0.5f), pan); }
void Audio::derrumbe(float f, float pan) { agregarVoz(V_DERRUMBE, std::min(1.0f, f), 2.2f, 45.0f, pan); }
void Audio::chispa(float f, float pan)   { agregarVoz(V_CHISPA, std::min(1.0f, f), 0.35f, 60.0f, pan); }
void Audio::alarmaAuto(float f, float pan) { agregarVoz(V_ALARMA_AUTO, std::min(1.0f, f) * 0.5f, 18.0f, 900.0f, pan); }
void Audio::paso(float f, float pan, int sup) {
    agregarVoz(V_PASO, std::min(1.0f, f) * 0.35f, sup == SUP_VIDRIO ? 0.16f : 0.09f, (float)sup, pan);
}

void Audio::callback(void* datos, unsigned char* flujo, int bytes) {
    static_cast<Audio*>(datos)->mezclar(reinterpret_cast<float*>(flujo), bytes / (int)(2 * sizeof(float)));
}

// Peines con amortiguamiento (pasa-bajos en la realimentación) + pasa-todo
float Audio::procesarReverb(int c, float x) {
    if (!peine[c][0]) return 0;
    float s = 0;
    for (int i = 0; i < NC; ++i) {
        float& v = peine[c][i][posPeine[c][i]];
        lpPeine[c][i] += (v - lpPeine[c][i]) * 0.45f;
        s += v;
        v = x + lpPeine[c][i] * 0.80f;
        if (++posPeine[c][i] >= largoPeine[c][i]) posPeine[c][i] = 0;
    }
    s *= 0.25f;
    for (int i = 0; i < NA; ++i) {
        float& b = pasa[c][i][posPasa[c][i]];
        float y = -s + b;
        b = s + b * 0.5f;
        s = y;
        if (++posPasa[c][i] >= largoPasa[c][i]) posPasa[c][i] = 0;
    }
    return s;
}

void Audio::mezclar(float* out, int n) {
    const float dt = 1.0f / frecuencia;
    const float objetivo = objetivoRetumbo.load();
    const bool sirena = alarmaActiva.load();
    const float vol = volumenGeneral.load();
    const float lejana = nivelSirenaLejana.load();
    const float revObj = objetivoReverb.load();
    for (int k = 0; k < n; ++k) {
        float L = 0, R = 0, envio = 0;
        reverb += (revObj - reverb) * 0.0002f;
        // ---- retumbo: ruido marrón (integrado) + subgrave modulado, ligeramente distinto por canal ----
        retumboActual += (objetivo - retumboActual) * 0.00015f;
        if (retumboActual > 0.001f) {
            marron = marron * 0.997f + ruido() * 0.06f;
            lp1 += (marron - lp1) * 0.02f;   lp2 += (lp1 - lp2) * 0.02f;
            lp1b += (marron - lp1b) * 0.025f; lp2b += (lp1b - lp2b) * 0.018f;
            faseSub += DOS_PI * 38.0f * dt;
            if (faseSub > DOS_PI) faseSub -= DOS_PI;
            float mod = 0.6f + 0.4f * std::sin(faseSub * 0.11f);
            float sub = 0.22f * std::sin(faseSub) * mod;
            L += retumboActual * (lp2 * 2.6f + sub);
            R += retumboActual * (lp2b * 2.6f + sub);
        }
        // ---- sirena de alerta sísmica: barrido 650–1050 Hz ----
        if (sirena) {
            tSirena += dt;
            float f = 850.0f + 200.0f * std::sin(DOS_PI * 0.9f * tSirena);
            faseSirena += DOS_PI * f * dt;
            if (faseSirena > DOS_PI) faseSirena -= DOS_PI;
            float x = 0.15f * std::tanh(2.5f * std::sin(faseSirena));
            L += x; R += x; envio += x * 0.5f;
        } else tSirena = 0;
        // ---- sirena lejana de ambulancia/bomberos (evacuación): ulular filtrado ----
        if (lejana > 0.001f) {
            tLejana += dt;
            float f = 700.0f + 450.0f * (0.5f + 0.5f * std::sin(DOS_PI * tLejana / 3.2f));
            faseLejana += DOS_PI * f * dt;
            if (faseLejana > DOS_PI) faseLejana -= DOS_PI;
            float x = std::tanh(1.8f * std::sin(faseLejana));
            lpLejana += (x - lpLejana) * 0.08f;          // la distancia quita los agudos
            float y = lpLejana * 0.07f * lejana;
            L += y * 0.8f; R += y; envio += y * 1.5f;
        }
        // ---- voces posicionales ----
        for (auto& v : voces) {
            if (!v.viva) continue;
            float x = 0, env = 1;
            switch (v.tipo) {
            case V_VIDRIO: {                    // ruido agudo + tintineos dispersos
                env = std::exp(-v.t * 5.0f);
                float r = ruido();
                v.lp += (r - v.lp) * 0.6f;
                v.fase += DOS_PI * (v.frec + 900.0f * std::sin(v.t * 37.0f)) * dt;
                x = (r - v.lp) * 0.8f + 0.25f * std::sin(v.fase) * std::exp(-v.t * 3.0f);
                if (ruido() > 0.9993f) { v.aux = 1.0f; v.aux2 = 2500.0f + 3500.0f * (ruido() * 0.5f + 0.5f); }
                v.aux *= 0.9993f;
                v.lp2 += DOS_PI * v.aux2 * dt;
                x += 0.35f * v.aux * std::sin(v.lp2);
                break;
            }
            case V_CRUJIDO: {                   // fricción con adherencia-deslizamiento → resonancia
                env = std::sin(3.14159f * std::min(1.0f, v.t / v.dur));
                v.fase += v.frec * (1.0f + 0.35f * std::sin(v.t * 7.0f) + 0.15f * ruido()) * dt;
                float pulso = 0;
                if (v.fase >= 1.0f) { v.fase -= 1.0f; pulso = 1.0f; }
                // resonador de dos polos (~420 Hz)
                const float w = DOS_PI * 420.0f / frecuencia, rr = 0.985f;
                float y = pulso + 2 * rr * std::cos(w) * v.lp - rr * rr * v.lp2;
                v.lp2 = v.lp; v.lp = y;
                x = y * 0.09f + ruido() * 0.02f * env;
                break;
            }
            case V_DERRUMBE: {                  // retumbo grave + golpes sueltos de escombros
                env = std::exp(-v.t * 1.6f);
                float r = ruido();
                v.lp += (r - v.lp) * 0.05f;
                v.lp2 += (v.lp - v.lp2) * 0.08f;
                if (ruido() > 0.9985f) v.aux = 1.0f;
                v.aux *= 0.996f;
                v.fase += DOS_PI * (v.frec + 40.0f * v.aux) * dt;
                x = v.lp2 * 4.0f + v.aux * std::sin(v.fase) * 0.9f + (r - v.lp) * 0.08f * env;
                break;
            }
            case V_CHISPA: {                    // chasquidos + zumbido de red (60 Hz y armónicos)
                env = std::exp(-v.t * 8.0f);
                float r = ruido();
                float chasquido = (std::fabs(r) > 0.985f) ? r * 2.0f : 0.0f;
                v.lp += (chasquido - v.lp) * 0.7f;
                v.fase += DOS_PI * v.frec * dt;
                float zumbido = std::sin(v.fase) * 0.3f + std::sin(3 * v.fase) * 0.2f + std::sin(5 * v.fase) * 0.12f;
                x = (chasquido - v.lp) * 0.9f + zumbido * 0.25f;
                break;
            }
            case V_ALARMA_AUTO: {               // bocina de alarma: dos tonos alternados, 0,3 s cada uno
                env = (v.t > v.dur - 1.0f) ? (v.dur - v.t) : 1.0f;
                float f = std::fmod(v.t, 0.6f) < 0.3f ? v.frec : v.frec * 1.45f;
                v.fase += DOS_PI * f * dt;
                if (v.fase > DOS_PI) v.fase -= DOS_PI;
                x = std::tanh(3.0f * std::sin(v.fase)) * 0.35f;
                v.lp += (x - v.lp) * 0.3f;       // suaviza los armónicos (distancia)
                x = v.lp;
                break;
            }
            case V_PASO: {                      // ráfaga corta filtrada según el piso
                env = std::exp(-v.t * (v.frec == 1 ? 45.0f : 60.0f));
                float r = ruido();
                if (v.frec == 0)      { v.lp += (r - v.lp) * 0.35f; x = (r - v.lp) * 0.7f + v.lp * 0.6f; }  // baldosa: clic
                else if (v.frec == 1) { v.lp += (r - v.lp) * 0.08f; x = v.lp * 2.2f; }                      // césped: apagado
                else { env = std::exp(-v.t * 22.0f); v.lp += (r - v.lp) * 0.7f;                             // vidrio: crujido
                       x = (r - v.lp) * (ruido() > 0.6f ? 1.4f : 0.2f); }
                break;
            }
            default: {                          // impacto: golpe grave + ruido filtrado
                env = std::exp(-v.t * (v.tipo == V_IMPACTO_FUERTE ? 4.5f : 18.0f));
                float r = ruido();
                v.lp += (r - v.lp) * (v.tipo == V_IMPACTO_FUERTE ? 0.04f : 0.15f);
                v.fase += DOS_PI * v.frec * (1.0f - 0.4f * v.t) * dt;
                x = v.lp * 2.0f + 0.6f * std::sin(v.fase);
            }
            }
            float s = x * env * v.amp * 0.55f;
            // panorámica de potencia constante
            float a = (v.pan + 1.0f) * 0.25f * 3.14159f;
            L += s * std::cos(a) * 1.414f;
            R += s * std::sin(a) * 1.414f;
            envio += s;
            v.t += dt;
            if (v.t > v.dur) v.viva = false;
        }
        // ---- reverberación ----
        float wl = procesarReverb(0, envio * 0.5f), wr = procesarReverb(1, envio * 0.5f);
        L += wl * reverb * 1.6f;
        R += wr * reverb * 1.6f;
        out[2 * k]     = std::max(-1.0f, std::min(1.0f, std::tanh(L * vol)));
        out[2 * k + 1] = std::max(-1.0f, std::min(1.0f, std::tanh(R * vol)));
    }
}
