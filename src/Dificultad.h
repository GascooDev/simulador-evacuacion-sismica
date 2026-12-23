// =====================================================================
//  Dificultad.h — Niveles del ejercicio (básico, intermedio, avanzado)
//  Cada nivel ajusta cuántos escombros caen, si caen cerca del usuario,
//  si hay montones que obligan a saltar, réplica durante la evacuación,
//  pérdida de equilibrio, daño por golpes y tiempo límite.
// =====================================================================
#pragma once

enum NivelDificultad { DIF_BASICO = 0, DIF_INTERMEDIO = 1, DIF_AVANZADO = 2 };

struct Dificultad {
    int   nivel = DIF_INTERMEDIO;
    const char* nombre = "INTERMEDIO";
    float factorEscombros = 1.8f;     // multiplica los escombros aleatorios del techo
    float cadenciaDirigidos = 4.5f;   // s entre escombros que caen cerca del usuario (0 = no)
    int   montones = 3;               // montones de escombros en las rutas (hay que saltar o rodear)
    bool  vigaSalidaB = false;        // viga caída en la salida B: pasar agachado
    bool  cableElectrico = true;      // cable caído con chispas (zona de peligro)
    bool  vidriosEnPiso = true;       // vidrios rotos: pisar reduce la velocidad
    float replica = 0.45f;            // PGA de la réplica como fracción del sismo (0 = sin réplica)
    float empuje = 0.08f;             // empuje lateral del suelo sobre quien está de pie
    float probTropiezo = 0.35f;       // probabilidad/s de tropezar caminando con el suelo en movimiento fuerte
    float danio = 1.0f;               // multiplica el daño de los golpes
    float polvoResidual = 0.18f;      // polvo que queda en el aire tras el colapso (visibilidad)
    float limiteEvacuacion = 180.0f;  // s para llegar al punto de reunión

    static Dificultad crear(int nivel) {
        Dificultad d;
        d.nivel = nivel;
        if (nivel == DIF_BASICO) {
            d.nombre = "BÁSICO"; d.factorEscombros = 0.8f; d.cadenciaDirigidos = 0; d.montones = 0;
            d.vigaSalidaB = false; d.cableElectrico = false; d.vidriosEnPiso = false; d.replica = 0;
            d.empuje = 0.045f; d.probTropiezo = 0; d.danio = 0.5f; d.polvoResidual = 0.05f; d.limiteEvacuacion = 300;
        } else if (nivel == DIF_AVANZADO) {
            d.nombre = "AVANZADO"; d.factorEscombros = 2.8f; d.cadenciaDirigidos = 2.6f; d.montones = 6;
            d.vigaSalidaB = true; d.cableElectrico = true; d.vidriosEnPiso = true; d.replica = 0.6f;
            d.empuje = 0.12f; d.probTropiezo = 0.7f; d.danio = 1.4f; d.polvoResidual = 0.30f; d.limiteEvacuacion = 120;
        }
        return d;
    }
};
