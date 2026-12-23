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

void Audio::agregarVoz(int tipo, float amp, float dur, float frec, float pan, float retraso, float aux, float aux2) {
    if (!dispositivo || amp < 0.01f) return;
    SDL_LockAudioDevice(dispositivo);
    int libre = -1, masVieja = 0;
    for (int i = 0; i < MAX_VOCES; ++i) {
        if (!voces[i].viva) { libre = i; break; }
        if (voces[i].t / voces[i].dur > voces[masVieja].t / voces[masVieja].dur) masVieja = i;
    }
    if (libre < 0) libre = masVieja;               // roba la voz más avanzada
    voces[libre] = {tipo, -retraso, dur, amp, std::max(-1.0f, std::min(1.0f, pan)), 0, 0, 0, frec, aux, aux2, true};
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
void Audio::paso(float f, float pan, int sup, bool corriendo) {
    // duración de la pisada según el suelo (la arena y los escombros "suenan" más tiempo)
    const float dur[] = {0.09f, 0.14f, 0.18f, 0.14f, 0.16f, 0.10f, 0.22f, 0.24f};
    const float amp[] = {0.32f, 0.30f, 0.38f, 0.36f, 0.20f, 0.30f, 0.30f, 0.45f};   // madera: el tablón resuena, más bajo
    sup = std::max(0, std::min(7, sup));
    agregarVoz(V_PASO, std::min(1.0f, f) * amp[sup] * (corriendo ? 1.45f : 1.0f), dur[sup] * (corriendo ? 0.85f : 1.0f),
               (float)sup, pan, 0, corriendo ? 1.0f : 0.0f, 0);
}

// ---- interfaz ----
// V_TONO: frec inicial, aux2 = frec final (deslizamiento), aux = 1 timbre de campana
void Audio::ui(int t) {
    switch (t) {
    case UI_CLIC:      agregarVoz(V_TONO, 0.35f, 0.06f, 1500, 0, 0, 0, 1300); break;
    case UI_CONFIRMAR: agregarVoz(V_TONO, 0.4f, 0.12f, 660, 0, 0, 1, 660);
                       agregarVoz(V_TONO, 0.4f, 0.25f, 990, 0, 0.09f, 1, 990); break;
    case UI_INFO:      agregarVoz(V_TONO, 0.3f, 0.22f, 1046, 0, 0, 1, 1046);
                       agregarVoz(V_TONO, 0.25f, 0.3f, 1568, 0, 0.07f, 1, 1568); break;
    case UI_ALERTA:    agregarVoz(V_TONO, 0.4f, 0.16f, 740, 0, 0, 0, 700);
                       agregarVoz(V_TONO, 0.4f, 0.2f, 740, 0, 0.18f, 0, 700); break;
    case UI_PELIGRO:   agregarVoz(V_TONO, 0.5f, 0.35f, 220, 0, 0, 2, 180); break;     // zumbido grave
    case UI_TIC:       agregarVoz(V_TONO, 0.18f, 0.03f, 2400, 0, 0, 0, 2400); break;
    case UI_EXITO: {                              // arpegio ascendente (do mayor) y acorde final
        const float n[] = {523, 659, 784, 1046};
        for (int k = 0; k < 4; ++k) agregarVoz(V_TONO, 0.35f, 0.5f, n[k], (k - 1.5f) * 0.2f, k * 0.11f, 1, n[k]);
        for (float f : {523.0f, 659.0f, 784.0f}) agregarVoz(V_TONO, 0.25f, 1.4f, f, 0, 0.48f, 1, f);
        break;
    }
    case UI_FRACASO: {                            // dos notas que bajan
        agregarVoz(V_TONO, 0.35f, 0.4f, 392, 0, 0, 1, 370);
        agregarVoz(V_TONO, 0.35f, 0.9f, 311, 0, 0.32f, 1, 262);
        break;
    }
    }
}
void Audio::estrella(int k) {
    const float f = 880.0f * std::pow(1.26f, (float)k);
    agregarVoz(V_TONO, 0.4f, 0.9f, f, (k - 1) * 0.35f, 0, 1, f);
    agregarVoz(V_TONO, 0.2f, 0.7f, f * 2.0f, (k - 1) * 0.35f, 0.04f, 1, f * 2.0f);
}
void Audio::ladrido(float f, float pan, int veces, float grave) {
    for (int k = 0; k < veces; ++k)                  // "¡guau, guau!": cada uno algo distinto
        agregarVoz(V_LADRIDO, std::min(1.0f, f) * (k ? 0.8f : 1.0f), (0.16f + 0.08f * grave) * (1.0f + 0.1f * ruido()),
                   (430.0f - 230.0f * grave) * (1.0f + 0.07f * ruido()), pan, k * (0.26f + 0.06f * ruido()), grave, 0);
}
void Audio::gemido(float f, float pan) {
    agregarVoz(V_TONO, std::min(1.0f, f) * 0.35f, 0.55f, 1150, pan, 0, 0, 780);
    agregarVoz(V_TONO, std::min(1.0f, f) * 0.25f, 0.45f, 1050, pan, 0.6f, 0, 820);
}
void Audio::silbato(float f, float pan) {
    agregarVoz(V_SILBATO, std::min(1.0f, f), 0.35f, 2900, pan, 0);
    agregarVoz(V_SILBATO, std::min(1.0f, f), 0.75f, 2900, pan, 0.48f);
}
void Audio::salto(float f) {
    agregarVoz(V_SALTO, std::min(1.0f, f) * 0.5f, 0.28f, 450.0f, 0, 0);
}
void Audio::latido(float f) {
    agregarVoz(V_LATIDO, std::min(1.0f, f), 0.18f, 58, 0, 0);
    agregarVoz(V_LATIDO, std::min(1.0f, f) * 0.7f, 0.2f, 52, 0, 0.24f);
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
            // más suave: menos saturación (tanh) y un pasa-bajos que quita lo estridente
            float x = 0.06f * std::tanh(1.6f * std::sin(faseSirena));
            lpSirena += (x - lpSirena) * 0.35f;
            L += lpSirena; R += lpSirena; envio += lpSirena * 0.4f;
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
        // ---- ambiente: viento (ruido filtrado con ráfagas) y pájaros afuera; zumbido de
        //      los fluorescentes (100 Hz y armónicos) adentro ----
        exteriorActual += (nivelExterior.load() - exteriorActual) * 0.00008f;
        interiorActual += (nivelInterior.load() - interiorActual) * 0.0002f;
        if (exteriorActual > 0.002f) {
            faseViento += dt * 0.13f;
            float rafaga = 0.55f + 0.45f * std::sin(faseViento * 6.2832f) * std::sin(faseViento * 2.3f + 1.0f);
            viento1 += (ruido() - viento1) * 0.012f;
            viento2 += (viento1 - viento2) * 0.03f;
            float w = (viento1 - viento2 * 0.6f) * 0.9f * rafaga * exteriorActual;
            L += w; R += w * 0.85f + viento2 * 0.1f * exteriorActual; envio += w * 0.2f;
            if (hayPajaros.load()) {
                tPajaro -= dt;
                if (tPajaro <= 0) {                     // un canto (2-5 gorjeos) cada pocos segundos
                    tPajaro = 1.2f + 3.5f * (ruido() * 0.5f + 0.5f);
                    int n = 2 + (int)((ruido() * 0.5f + 0.5f) * 3.99f);
                    float base = 2600.0f + 1600.0f * (ruido() * 0.5f + 0.5f), pan = ruido() * 0.9f;
                    for (int g = 0; g < n; ++g)
                        for (auto& v : voces)
                            if (!v.viva) { v = {V_PAJARO, -g * 0.11f, 0.085f, 0.22f * exteriorActual, pan, 0, 0, 0, base * (1.0f + 0.08f * g), 0, 0, true}; break; }
                }
            }
        }
        if (interiorActual > 0.002f) {
            faseZumbido += DOS_PI * 100.0f * dt;
            if (faseZumbido > DOS_PI) faseZumbido -= DOS_PI;
            float z = (std::sin(faseZumbido) + 0.5f * std::sin(2 * faseZumbido) + 0.3f * std::sin(3 * faseZumbido)) * 0.012f * interiorActual;
            L += z; R += z;
        }
        // ---- voces posicionales ----
        for (auto& v : voces) {
            if (!v.viva) continue;
            if (v.t < 0) { v.t += dt; continue; }      // aún no empieza (notas encadenadas)
            float x = 0, env = 1;
            switch (v.tipo) {
            case V_TONO: {                      // tono de interfaz; aux = 1 campana, 2 zumbido
                const float u = v.t / v.dur;
                env = std::min(1.0f, v.t / 0.004f) * (v.aux >= 1.0f ? std::exp(-u * 4.0f) : (1.0f - u));
                const float f = v.frec + (v.aux2 - v.frec) * std::min(1.0f, u);
                v.fase += DOS_PI * f * dt;
                if (v.fase > DOS_PI * 8) v.fase -= DOS_PI * 8;
                if (v.aux >= 2.0f) x = std::tanh(4.0f * std::sin(v.fase)) * 0.5f;
                else if (v.aux >= 1.0f) x = std::sin(v.fase) + 0.35f * std::sin(2.0f * v.fase) * std::exp(-u * 6) + 0.18f * std::sin(3.01f * v.fase) * std::exp(-u * 9);
                else x = std::sin(v.fase);
                x *= 0.5f;
                break;
            }
            case V_LADRIDO: {                   // "guau": tono que sube y cae, dos formantes y soplo
                const float u = v.t / v.dur, grave = v.aux;
                env = std::min(1.0f, v.t / 0.008f) * std::exp(-u * 2.5f) * (1.0f - u);
                const float f0 = v.frec * (0.8f + 0.5f * std::sin(3.14159f * std::min(1.0f, u * 1.25f)));
                v.fase += f0 * dt;
                float pulso = 0;
                if (v.fase >= 1.0f) { v.fase -= 1.0f; pulso = 1.0f; }
                float exc = pulso + ruido() * (v.t < 0.03f ? 0.6f : 0.12f);      // soplo al inicio
                if (grave > 0.5f) exc *= 1.0f + 0.3f * std::sin(DOS_PI * 30.0f * v.t);   // gruñido del perro grande
                const float F1 = 700.0f - 260.0f * grave, F2 = 1750.0f - 450.0f * grave;
                const float w1 = DOS_PI * F1 / frecuencia, w2 = DOS_PI * F2 / frecuencia, q1 = 0.94f, q2 = 0.92f;
                float y1 = exc + 2 * q1 * std::cos(w1) * v.lp - q1 * q1 * v.lp2;  v.lp2 = v.lp; v.lp = y1;
                float y2 = exc + 2 * q2 * std::cos(w2) * v.r1 - q2 * q2 * v.r2;   v.r2 = v.r1;  v.r1 = y2;
                x = (y1 * 0.28f + y2 * 0.16f) * 0.9f;
                break;
            }
            case V_SILBATO: {                   // silbato de árbitro: tono con trino de la bolita + soplo
                env = std::min(1.0f, v.t / 0.02f) * std::min(1.0f, (v.dur - v.t) / 0.05f);
                const float trino = std::sin(DOS_PI * 32.0f * v.t);
                v.fase += DOS_PI * (v.frec + 260.0f * trino) * dt;
                if (v.fase > DOS_PI) v.fase -= DOS_PI;
                x = (std::sin(v.fase) * (0.75f + 0.25f * trino) + ruido() * 0.08f) * 0.6f;
                break;
            }
            case V_SALTO: {                     // "fffuu": aire que sube de tono al impulsarse
                const float u = v.t / v.dur;
                env = std::sin(3.14159f * u) * (1.0f - 0.4f * u);
                const float fc = v.frec + 1300.0f * u, w = DOS_PI * fc / frecuencia, q = 0.9f;
                float y = ruido() + 2 * q * std::cos(w) * v.lp - q * q * v.lp2;
                v.lp2 = v.lp; v.lp = y;
                x = y * 0.09f;
                break;
            }
            case V_LATIDO: {                    // golpe grave y sordo
                env = std::exp(-v.t * 22.0f);
                v.fase += DOS_PI * v.frec * (1.0f - 0.3f * v.t / v.dur) * dt;
                x = std::sin(v.fase) * 1.4f;
                break;
            }
            case V_PAJARO: {                    // gorjeo: barrido rápido hacia arriba con trino
                const float u = v.t / v.dur;
                env = std::sin(3.14159f * u);
                v.fase += DOS_PI * v.frec * (0.85f + 0.4f * u + 0.06f * std::sin(v.t * 380.0f)) * dt;
                if (v.fase > DOS_PI) v.fase -= DOS_PI;
                x = std::sin(v.fase) * 0.45f;
                break;
            }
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
            case V_PASO: {                      // pisada: golpe del talón + textura de la superficie
                const int sup = (int)v.frec;
                const float u = v.t / v.dur, brillo = v.aux > 0.5f ? 1.3f : 1.0f;
                float r = ruido();
                // golpe del talón (grave y corto), más marcado al correr
                v.fase += DOS_PI * (sup == SUP_MADERA ? 95.0f : 70.0f) * dt;
                float talon = std::sin(v.fase) * std::exp(-v.t * 55.0f) *
                              (sup == SUP_ARENA || sup == SUP_CESPED ? 0.35f : sup == SUP_MADERA ? 0.45f : 0.8f);
                switch (sup) {
                case SUP_BALDOSA:                    // clic seco
                    env = std::exp(-v.t * 60.0f);
                    v.lp += (r - v.lp) * 0.35f;
                    x = (r - v.lp) * 0.75f * brillo + v.lp * 0.5f;
                    break;
                case SUP_CESPED:                     // roce suave y apagado
                    env = std::exp(-v.t * 26.0f) * std::min(1.0f, v.t / 0.012f);
                    v.lp += (r - v.lp) * 0.10f; v.lp2 += (v.lp - v.lp2) * 0.25f;
                    x = (v.lp - v.lp2 * 0.5f) * 2.0f;
                    break;
                case SUP_VIDRIO:                     // crujido + tintineos
                    env = std::exp(-v.t * 20.0f);
                    v.lp += (r - v.lp) * 0.7f;
                    x = (r - v.lp) * (ruido() > 0.55f ? 1.3f : 0.15f);
                    if (ruido() > 0.9975f) v.aux2 = 1.0f;
                    v.aux2 *= 0.995f;
                    x += v.aux2 * std::sin(v.t * DOS_PI * 5200.0f) * 0.6f;
                    break;
                case SUP_TIERRA: {                   // grava: granos que crujen
                    env = std::exp(-v.t * 22.0f);
                    float grano = (ruido() > 0.93f - 0.1f * (1 - u)) ? ruido() : 0.0f;
                    v.lp += (grano - v.lp) * 0.45f;
                    x = (grano - v.lp) * 1.3f * brillo + r * 0.08f;
                    break;
                }
                case SUP_MADERA: {                   // golpe hueco: tablón que resuena (~210 Hz)
                    env = std::exp(-v.t * 16.0f);
                    const float w = DOS_PI * 210.0f / frecuencia, rr = 0.992f;
                    float exc = v.t < 0.004f ? r : 0.0f;
                    float y = exc + 2 * rr * std::cos(w) * v.lp - rr * rr * v.lp2;
                    v.lp2 = v.lp; v.lp = y;
                    x = y * 0.14f + (v.t < 0.01f ? r * 0.3f : 0.0f);
                    break;
                }
                case SUP_CONCRETO:                   // golpe sordo + leve arrastre
                    env = std::exp(-v.t * 38.0f);
                    v.lp += (r - v.lp) * 0.2f;
                    x = v.lp * 1.1f + (r - v.lp) * 0.25f * brillo;
                    break;
                case SUP_ARENA:                      // se hunde: roce blando y largo
                    env = std::sin(3.14159f * u) * std::exp(-u * 1.5f);
                    v.lp += (r - v.lp) * 0.06f; v.lp2 += (v.lp - v.lp2) * 0.3f;
                    x = (v.lp - v.lp2 * 0.3f) * 2.4f;
                    break;
                default: {                           // escombros: golpe + traqueteo de piedras
                    env = std::exp(-v.t * 12.0f);
                    if (ruido() > 0.985f) { v.aux2 = 1.0f; v.lp2 = 600.0f + 1400.0f * (ruido() * 0.5f + 0.5f); }
                    v.aux2 *= 0.993f;
                    v.lp += DOS_PI * v.lp2 * dt;
                    x = v.aux2 * std::sin(v.lp) * 0.7f + r * 0.12f * std::exp(-v.t * 30.0f);
                }
                }
                x += talon;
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
