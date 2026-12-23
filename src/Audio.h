// =====================================================================
//  Audio.h — Sonido procedural estéreo con SDL2 (sin archivos externos)
//  Todo se sintetiza en el callback de audio:
//  · Retumbo del sismo (ruido marrón filtrado + subgrave, sigue a la intensidad)
//  · Alarma tipo SASPe (sirena de dos tonos) y sirena lejana de emergencia
//  · Voces posicionales (panorámica de potencia constante y atenuación):
//    impactos, vidrios, crujidos de la estructura, derrumbes, chispas y pasos
//  · Reverberación de Schroeder (4 filtros peine + 2 pasa-todo) cuya
//    cantidad depende del ambiente (aula, pasillo, exterior)
//  · Interfaz (clics, avisos, estrellas, fanfarria), ladridos, silbato,
//    latido y ambiente continuo: viento y pájaros afuera, zumbido de los
//    fluorescentes adentro
// =====================================================================
#pragma once
#include <atomic>

class Audio {
public:
    enum Superficie { SUP_BALDOSA = 0, SUP_CESPED = 1, SUP_VIDRIO = 2, SUP_TIERRA = 3, SUP_MADERA = 4,
                      SUP_CONCRETO = 5, SUP_ARENA = 6, SUP_ESCOMBROS = 7 };

    bool iniciar();
    void cerrar();
    void retumbo(float intensidad) { objetivoRetumbo = intensidad; }
    void alarma(bool activa) { alarmaActiva = activa; }
    void sirenaLejana(float nivel) { nivelSirenaLejana = nivel; }
    void reverberacion(float r) { objetivoReverb = r; }
    void volumen(float v) { volumenGeneral = v; }
    // pan: -1 izquierda … +1 derecha (fuerza ya atenuada por la distancia)
    void impacto(float fuerza, bool fuerte, float pan = 0);
    void vidrio(float fuerza, float pan = 0);
    void crujido(float fuerza, float pan = 0);
    void derrumbe(float fuerza, float pan = 0);
    void chispa(float fuerza, float pan = 0);
    void paso(float fuerza, float pan, int superficie, bool corriendo = false);
    void alarmaAuto(float fuerza, float pan);
    // interfaz: sonidos sin posición
    enum SonidoUI { UI_CLIC, UI_CONFIRMAR, UI_INFO, UI_ALERTA, UI_PELIGRO, UI_EXITO, UI_FRACASO, UI_TIC };
    void ui(int tipo);
    void estrella(int k);                       // k-ésima estrella del resultado (sube de tono)
    void ladrido(float fuerza, float pan, int veces = 2, float grave = 0);   // grave 0..1 (perro grande)
    void silbato(float fuerza, float pan);      // silbato del docente: dos pitazos
    void gemido(float fuerza, float pan);       // perro asustado
    void latido(float fuerza);                  // salud baja
    void salto(float fuerza);                   // aire al impulsarse en un salto
    // ambiente continuo (0..1): exterior = viento y pájaros, interior = zumbido de fluorescentes
    void ambiente(float exterior, float interior, bool pajaros) {
        nivelExterior = exterior; nivelInterior = interior; hayPajaros = pajaros;
    }
    bool activo() const { return dispositivo != 0; }

private:
    enum TipoVoz { V_IMPACTO, V_IMPACTO_FUERTE, V_VIDRIO, V_CRUJIDO, V_DERRUMBE, V_CHISPA, V_PASO, V_ALARMA_AUTO,
                   V_TONO, V_LADRIDO, V_SILBATO, V_LATIDO, V_PAJARO, V_SALTO };
    static void callback(void* datos, unsigned char* flujo, int bytes);
    void mezclar(float* salida, int marcos);
    unsigned dispositivo = 0;
    int frecuencia = 44100;
    std::atomic<float> objetivoRetumbo{0}, volumenGeneral{0.8f}, nivelSirenaLejana{0}, objetivoReverb{0.25f};
    std::atomic<bool> alarmaActiva{false};
    std::atomic<float> nivelExterior{0}, nivelInterior{0};
    std::atomic<bool> hayPajaros{true};
    float exteriorActual = 0, interiorActual = 0, viento1 = 0, viento2 = 0, faseViento = 0, faseZumbido = 0, tPajaro = 0;
    // estado del sintetizador (solo lo toca el hilo de audio, salvo las voces)
    float retumboActual = 0, marron = 0, lp1 = 0, lp2 = 0, lp1b = 0, lp2b = 0, faseSub = 0;
    float faseSirena = 0, tSirena = 0, lpSirena = 0, faseLejana = 0, tLejana = 0, lpLejana = 0, reverb = 0.25f;
    unsigned semillaRuido = 12345;
    struct Voz {
        int tipo; float t, dur, amp, pan, lp, lp2, fase, frec, aux, aux2; bool viva;
        float r1 = 0, r2 = 0;                   // segundo resonador (formantes del ladrido)
    };
    static const int MAX_VOCES = 40;
    Voz voces[MAX_VOCES] = {};
    // reverberación de Schroeder
    static const int NC = 4, NA = 2;
    float* peine[2][NC] = {};
    int    largoPeine[2][NC] = {}, posPeine[2][NC] = {};
    float  lpPeine[2][NC] = {};
    float* pasa[2][NA] = {};
    int    largoPasa[2][NA] = {}, posPasa[2][NA] = {};
    float ruido();
    // retraso: s antes de sonar (encadena notas); aux, aux2: parámetros propios del tipo
    void agregarVoz(int tipo, float amp, float dur, float frec, float pan, float retraso = 0, float aux = 0, float aux2 = 0);
    float procesarReverb(int canal, float x);
};
