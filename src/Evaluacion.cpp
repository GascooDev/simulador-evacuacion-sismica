// =====================================================================
//  Evaluacion.cpp — Métricas, puntaje, retroalimentación y CSV
// =====================================================================
#include "Evaluacion.h"
#include "Jugador.h"
#include "Escenario.h"
#include "Navegacion.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <vector>
#include <filesystem>

void Evaluador::reiniciar(int zonas, int salidas) {
    *this = Evaluador();
    totalZonas = zonas;
    totalSalidas = salidas;
}

void Evaluador::registrar(float t, const std::string& tipo, const std::string& det) {
    eventos.push_back({t, tipo, det});
    std::printf("[Evento %7.2f s] %s %s\n", t, tipo.c_str(), det.c_str());
}

void Evaluador::golpe(float t, const std::string& que) {
    if (t - tUltimoGolpe < 1.0f) return;
    tUltimoGolpe = t;
    ++golpes;
    registrar(t, "GOLPEADO", que);
}

void Evaluador::contacto(float t, const std::string& que) {
    if (t - tUltimoContacto < 1.5f) return;
    tUltimoContacto = t;
    ++contactos;
    registrar(t, "CONTACTO", que);
}

// CU-03: el usuario "reconoce" un cartel si lo mira (cono de 30°), a menos
// de 10 m y con línea de vista libre de muros.
void Evaluador::reconocimiento(float t, const Jugador& j, const Escenario& e, const Navegacion& n) {
    Vec3 ojo = j.pos + Vec3(0, j.alturaOjos, 0);
    Vec3 fw = j.adelante();
    auto visto = [&](const Vec3& cartel, int dir) {
        if (longitud(cartel - ojo) > 10.0f) return false;
        if (punto(normalizar(cartel - ojo), fw) < 0.866f) return false;
        Vec3 normal = dir == 0 ? Vec3(1, 0, 0) : dir == 1 ? Vec3(-1, 0, 0) : dir == 2 ? Vec3(0, 0, 1) : Vec3(0, 0, -1);
        if (punto(ojo - cartel, normal) <= 0) return false;      // se ve por delante
        return n.lineaVista(j.pos, cartel + normal * 0.6f, true);
    };
    for (int i = 0; i < (int)e.zonas.size(); ++i)
        if (!zonasVistas.count(i) && visto(e.zonas[i].cartel, e.zonas[i].dirCartel)) {
            zonasVistas.insert(i);
            registrar(t, "RECONOCE_ZONA", e.zonas[i].sala);
        }
    for (int i = 0; i < (int)e.salidas.size(); ++i)
        if (!salidasVistas.count(i) && visto(e.salidas[i].cartel, e.salidas[i].dirCartel)) {
            salidasVistas.insert(i);
            registrar(t, "RECONOCE_SALIDA", e.salidas[i].nombre);
        }
}

void Evaluador::actualizar(float t, float dt, Fase fase, const Jugador& j, const Escenario& e,
                           const MundoFisico& f, const Navegacion& n, float intens) {
    if (fase == F_EXPLORACION) { reconocimiento(t, j, e, n); return; }
    if (fase < F_ALERTA || fase > F_EVACUACION) return;
    distancia = j.distancia;
    int z = e.zonaSeguraEn(j.pos);
    bool protegido = z >= 0 && j.agachado;

    // primera respuesta = acción protectora tras la alerta: agacharse o acercarse
    // al menos 0.5 m a una zona segura (no cuenta seguir caminando sin rumbo)
    float dZona = 1e9f;
    for (const auto& zs : e.zonas) dZona = std::min(dZona, distanciaXZ(j.pos, zs.area.centro()));
    if (dZonaAlerta < 0) dZonaAlerta = dZona;
    if (tRespuesta < 0 && (j.agachado || dZona < dZonaAlerta - 0.5f || (z >= 0 && j.seMovio))) {
        tRespuesta = t;
        registrar(t, "PRIMERA_RESPUESTA", j.agachado ? "se agachó" : "se dirigió a una zona segura");
    }
    if ((fase == F_ALERTA || fase == F_SISMO) && z >= 0 && tZona < 0) {
        tZona = t;
        registrar(t, "LLEGA_ZONA_SEGURA", e.zonas[z].sala);
    }

    if (fase == F_SISMO && intens > 0.2f) {
        tFuerte += dt;
        if (protegido) tProtegido += dt;
        if (j.agachado && z < 0) tAgachadoFuera += dt;
        std::string r = e.zonaRiesgo(j.pos, f);
        if (!r.empty()) {
            tRiesgo += dt;
            if (!enRiesgoAntes) { ++errRiesgo; registrar(t, "ZONA_DE_RIESGO", r); }
        }
        enRiesgoAntes = !r.empty();
        bool fuera = !e.dentroEdificio(j.pos) || e.salidaEn(j.pos) >= 0;
        if (fuera && !fueraAntes) { ++errSalirSismo; registrar(t, "SALE_DURANTE_SISMO", "evacuó con el suelo en movimiento"); }
        fueraAntes = fuera;
        if (j.corriendo && !corriendoAntes) { ++errCorrer; registrar(t, "CORRE", "durante el sismo"); }
        corriendoAntes = j.corriendo;
    } else if (fase == F_EVACUACION) {
        if (distFinSismo < 0) { distFinSismo = n.distancia(j.pos); distMin = distFinSismo; }
        if (tInicioEvac < 0 && j.seMovio && !j.agachado) { tInicioEvac = t; registrar(t, "INICIA_EVACUACION"); }
        if (j.corriendo && !corriendoAntes) { ++errCorrer; registrar(t, "CORRE", "durante la evacuación"); }
        corriendoAntes = j.corriendo;
        float d = n.distancia(j.pos);
        if (std::isfinite(d)) {
            if (d < distMin) distMin = d;
            else if (d > distMin + 3.0f) {
                ++retrocesos;
                char buf[64]; std::snprintf(buf, sizeof(buf), "se alejó %.1f m de la meta", d - distMin);
                registrar(t, "RETROCESO", buf);
                distMin = d;
            }
        }
        const Sala* sala = e.salaEn(j.pos);
        if (!vioBloqueo && !e.idxBloqueo.empty() && sala && sala->nombre == "Aula" &&
            distanciaXZ(j.pos, e.bloqueoPos) < 2.5f) {
            vioBloqueo = true;
            registrar(t, "ENCUENTRA_BLOQUEO", e.bloqueo == 0 ? "derrumbe en la puerta A" : "derrumbe en la puerta B");
        }
        int s = e.salidaEn(j.pos);
        if (s >= 0 && salidaUsada < 0) {
            salidaUsada = s; tSalida = t;
            registrar(t, "CRUZA_SALIDA", e.salidas[s].nombre);
        }
    }
}

void Evaluador::estadisticasRendimiento() {
    if (rendimiento.empty()) return;
    std::vector<float> fm, fis;
    for (const auto& m : rendimiento) {
        fm.push_back(m.frameMs); fis.push_back(m.fisicaMs);
        trisMax = std::max(trisMax, m.triangulos);
        llamadasMax = std::max(llamadasMax, m.llamadas);
    }
    std::sort(fm.begin(), fm.end());
    std::sort(fis.begin(), fis.end());
    float mediana = fm[fm.size() / 2];
    fpsMediana = mediana > 0 ? 1000.0f / mediana : 0;
    p95ms = fm[(size_t)(fm.size() * 0.95f)];
    p95fisica = fis[(size_t)(fis.size() * 0.95f)];
    int lentos = 0;
    for (float v : fm) if (v > 33.33f) ++lentos;
    pctLentos = 100.0f * lentos / fm.size();
}

void Evaluador::finalizar(float t, bool completo, unsigned semilla, float pga, int bloqueo,
                          int replanes, int aSalvo, int agentes) {
    tFin = t;
    completado = completo;
    if (completo) { tLlegada = t; registrar(t, "LLEGA_PUNTO_REUNION"); }
    else registrar(t, abandonado ? "SESION_INTERRUMPIDA" : herido ? "HERIDO" : "TIEMPO_AGOTADO");
    estadisticasRendimiento();

    // ---------------- puntaje (0–100) ----------------
    float fracProt = tFuerte > 0 ? limitar(tProtegido / (tFuerte * 0.8f), 0, 1) : 0;
    pProteccion = 35.0f * fracProt;
    float reac = tiempoReaccion();
    pReaccion = reac >= 0 ? 15.0f * limitar(1.0f - (reac - 2.0f) / 8.0f, 0, 1) : 0;
    pEvacuacion = 0;
    if (completo && tFinSismo >= 0) {
        float tEv = tLlegada - tFinSismo;
        float ref = (distFinSismo > 0 && std::isfinite(distFinSismo) ? distFinSismo : 30.0f) / 1.2f + 12.0f;
        pEvacuacion = 25.0f * limitar(ref / std::max(tEv, 1.0f), 0.4f, 1.0f);
    }
    int errores = errSalirSismo + errRiesgo + errCorrer + golpes + retrocesos + descargas;
    pConducta = std::max(0.0f, 25.0f - 5.0f * errores - 3.0f * tropiezos - 1.0f * std::min(contactos, 5));
    if (tReplicaFuerte > 1.0f) pConducta = std::max(0.0f, pConducta - 6.0f * (1.0f - limitar(tReplicaProtegido / tReplicaFuerte, 0, 1)));
    pConducta = std::max(0.0f, pConducta - std::min(6.0f, 0.25f * tPeligroExterior));
    if (!completo) pConducta *= 0.5f;
    puntaje = pProteccion + pReaccion + pEvacuacion + pConducta;
    if (herido) puntaje = std::min(puntaje, 40.0f);
    nivel = puntaje >= 80 ? "PREPARADO" : puntaje >= 60 ? "EN PROCESO" : "NECESITA REFUERZO";

    // ---------------- retroalimentación (CU-09) ----------------
    char b[256];
    retro.clear();
    if (reac >= 0 && reac <= 3) { std::snprintf(b, sizeof(b), "Reaccionaste rápido a la alerta (%.1f s).", reac); retro.push_back(b); }
    else if (reac > 3) { std::snprintf(b, sizeof(b), "Tardaste %.1f s en reaccionar: al oír la alerta, actúa de inmediato.", reac); retro.push_back(b); }
    else retro.push_back("No reaccionaste a la alerta sísmica.");
    if (tZona >= 0 && fracProt > 0.7f) retro.push_back("Bien: te protegiste en una zona segura (agachado) durante el movimiento.");
    else if (tZona >= 0) retro.push_back("Llegaste a una zona segura, pero no permaneciste agachado (C) el tiempo suficiente.");
    else retro.push_back("No llegaste a una zona segura: ubica antes los carteles ZONA SEGURA junto a columnas.");
    if (tAgachadoFuera > 3) retro.push_back("Te agachaste fuera de una zona segura; busca primero la zona señalizada más cercana.");
    if (errRiesgo) { std::snprintf(b, sizeof(b), "Estuviste %.0f s junto a ventanas o estantes altos durante el sismo.", tRiesgo); retro.push_back(b); }
    if (errSalirSismo) retro.push_back("Intentaste salir mientras el suelo se movía: primero protégete, luego evacúa.");
    if (errCorrer) retro.push_back("Corriste: recuerda 'no corro, no grito, no empujo' (INDECI).");
    if (golpes) { std::snprintf(b, sizeof(b), "Te golpearon %d objeto(s) caído(s): fuera de la zona segura estás expuesto.", golpes); retro.push_back(b); }
    if (vioBloqueo && salidaUsada >= 0) retro.push_back("Encontraste la ruta bloqueada y cambiaste de recorrido: correcto.");
    if (retrocesos) { std::snprintf(b, sizeof(b), "Retrocediste %d vez(ces); reconocer rutas antes del sismo ahorra tiempo.", retrocesos); retro.push_back(b); }
    if (herido) retro.push_back("Quedaste herido: protegerte durante el sismo evita la mayoría de golpes.");
    if (tropiezos) { std::snprintf(b, sizeof(b), "Perdiste el equilibrio %d vez(ces): con el suelo en movimiento, agáchate en lugar de caminar.", tropiezos); retro.push_back(b); }
    if (descargas) retro.push_back("Tocaste un cable eléctrico caído: mantente a distancia de cables y chispas.");
    if (pisoVidrios) retro.push_back("Pisaste vidrios rotos: avanza lejos de las ventanas dañadas.");
    if (tPeligroExterior > 2.0f) {
        std::snprintf(b, sizeof(b), "Al evacuar pasaste %.0f s bajo postes, árboles o junto a la fachada: rodéalos a más distancia que su altura.", tPeligroExterior);
        retro.push_back(b);
    }
    if (golpesPoste) retro.push_back("Te alcanzó un poste de luz al caer: no camines junto a postes mientras tiembla.");
    if (!justificacionReunion.empty()) retro.push_back(justificacionReunion);
    if (tReplicaFuerte > 1.0f) {
        if (tReplicaProtegido / tReplicaFuerte > 0.6f) retro.push_back("Durante la réplica te protegiste correctamente.");
        else retro.push_back("En la réplica, detente y protégete (o aléjate de la fachada si estás afuera).");
    }
    if (completo) { std::snprintf(b, sizeof(b), "Evacuaste por %s y llegaste al punto de reunión.", salidaUsada >= 0 ? "la salida correcta" : "una ruta alterna"); retro.push_back(b); }
    else retro.push_back("No completaste la evacuación hasta el punto de reunión.");
    std::snprintf(b, sizeof(b), "Ocupantes virtuales a salvo: %d de %d.", aSalvo, agentes);
    retro.push_back(b);

    guardarCSV(semilla, pga, bloqueo, replanes);
}

void Evaluador::guardarCSV(unsigned semilla, float pga, int bloqueo, int replanes) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories("resultados", ec);
    char sello[32];
    std::time_t ahora = std::time(nullptr);
    std::strftime(sello, sizeof(sello), "%Y%m%d_%H%M%S", std::localtime(&ahora));
    char fecha[32];
    std::strftime(fecha, sizeof(fecha), "%Y-%m-%d %H:%M:%S", std::localtime(&ahora));

    // 1) resumen por sesión (se acumula: sirve para comparar pretest/postest)
    std::string ruta = "resultados/sesiones.csv";
    bool nuevo = !fs::exists(ruta);
    std::ofstream s(ruta, std::ios::app);
    if (nuevo)
        s << "fecha,modo,semilla,pga_g,bloqueo,completado,puntaje,nivel,t_reaccion_s,t_zona_segura_s,pct_protegido,"
             "t_riesgo_s,err_salir_sismo,err_zona_riesgo,err_correr,golpes,contactos,retrocesos,salida,"
             "t_evacuacion_s,distancia_m,zonas_reconocidas,salidas_reconocidas,replanificaciones_agentes,"
             "fps_mediana,p95_frame_ms,pct_frames_lentos,p95_fisica_ms,triangulos_max,draw_calls_max,"
             "dificultad,salud_final,herido,tropiezos,saltos,descargas,pct_protegido_replica,t_peligro_exterior_s\n";
    float tz = (tZona >= 0 && tAlerta >= 0) ? tZona - tAlerta : -1;
    float tev = (completado && tFinSismo >= 0) ? tLlegada - tFinSismo : -1;
    char linea[1400];
    std::snprintf(linea, sizeof(linea),
        "%s,%s,%u,%.2f,%s,%d,%.1f,%s,%.2f,%.2f,%.1f,%.1f,%d,%d,%d,%d,%d,%d,%s,%.1f,%.1f,%d/%d,%d/%d,%d,%.1f,%.2f,%.2f,%.3f,%d,%d,"
        "%s,%.0f,%d,%d,%d,%d,%.1f,%.1f\n",
        fecha, modoDemo ? "demo" : "usuario", semilla, pga, bloqueo == 0 ? "puerta_A" : "puerta_B", completado ? 1 : 0, puntaje, nivel.c_str(),
        tiempoReaccion(), tz, tFuerte > 0 ? 100 * tProtegido / tFuerte : 0, tRiesgo, errSalirSismo, errRiesgo, errCorrer,
        golpes, contactos, retrocesos, salidaUsada == 0 ? "A" : salidaUsada == 1 ? "B" : "-", tev, distancia,
        (int)zonasVistas.size(), totalZonas, (int)salidasVistas.size(), totalSalidas, replanes,
        fpsMediana, p95ms, pctLentos, p95fisica, trisMax, llamadasMax,
        dificultad.c_str(), salud, herido ? 1 : 0, tropiezos, saltos, descargas,
        tReplicaFuerte > 0 ? 100 * tReplicaProtegido / tReplicaFuerte : -1.0f, tPeligroExterior);
    s << linea;

    // 2) eventos con marca de tiempo
    archivoEventos = std::string("resultados/eventos_") + sello + ".csv";
    std::ofstream e(archivoEventos);
    e << "t_s,evento,detalle\n";
    for (const auto& ev : eventos) e << ev.t << "," << ev.tipo << ",\"" << ev.detalle << "\"\n";

    // 3) rendimiento por fotograma (perfilador)
    std::ofstream r(std::string("resultados/rendimiento_") + sello + ".csv");
    r << "t_s,frame_ms,fisica_ms,triangulos,draw_calls,cuerpos,cuerpos_despiertos\n";
    for (const auto& m : rendimiento)
        r << m.t << "," << m.frameMs << "," << m.fisicaMs << "," << m.triangulos << "," << m.llamadas << ","
          << m.cuerpos << "," << m.despiertos << "\n";
    e.close(); r.close();
    podarResultados();
    std::printf("[Evaluación] Resultados guardados en resultados/ (sesiones.csv, eventos_%s.csv, rendimiento_%s.csv)\n", sello, sello);
}

// Para no acumular archivos: se conservan los eventos y el rendimiento de las últimas
// SESIONES_CON_DETALLE partidas y las últimas FILAS_RESUMEN filas de sesiones.csv.
void Evaluador::podarResultados() {
    namespace fs = std::filesystem;
    const size_t SESIONES_CON_DETALLE = 5, FILAS_RESUMEN = 30;
    std::error_code ec;
    for (const char* prefijo : {"eventos_", "rendimiento_"}) {
        std::vector<fs::path> archivos;
        for (const auto& f : fs::directory_iterator("resultados", ec))
            if (f.is_regular_file() && f.path().filename().string().rfind(prefijo, 0) == 0 && f.path().extension() == ".csv")
                archivos.push_back(f.path());
        std::sort(archivos.begin(), archivos.end());          // el sello AAAAMMDD_HHMMSS ordena por fecha
        for (size_t i = 0; i + SESIONES_CON_DETALLE < archivos.size(); ++i) fs::remove(archivos[i], ec);
    }
    std::ifstream in("resultados/sesiones.csv");
    std::vector<std::string> filas;
    for (std::string l; std::getline(in, l);) if (!l.empty()) filas.push_back(l);
    in.close();
    if (filas.size() > FILAS_RESUMEN + 1) {
        std::ofstream out("resultados/sesiones.csv", std::ios::trunc);
        out << filas[0] << "\n";                              // encabezado
        for (size_t i = filas.size() - FILAS_RESUMEN; i < filas.size(); ++i) out << filas[i] << "\n";
    }
}
