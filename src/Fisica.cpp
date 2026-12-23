// =====================================================================
//  Fisica.cpp — Motor de cuerpos rígidos para el escenario sísmico
// =====================================================================
#include "Fisica.h"

int MundoFisico::agregar(const CuerpoRigido& c) {
    cuerpos.push_back(c);
    cuerpos.back().mitadOriginal = c.mitad;
    return (int)cuerpos.size() - 1;
}

void MundoFisico::prepararEstaticos() {
    semiEspesorMinEstatico = 0.5f;
    for (const AABB& s : estaticos) {
        Vec3 m = s.mitad();
        semiEspesorMinEstatico = std::min(semiEspesorMinEstatico, std::min(m.x, std::min(m.y, m.z)));
    }
    semiEspesorMinEstatico = std::max(semiEspesorMinEstatico, 0.01f);
}

int MundoFisico::cuerposDespiertos() const {
    int n = 0;
    for (const auto& b : cuerpos) if (b.activo && !b.dormido) ++n;
    return n;
}

void MundoFisico::impacto(CuerpoRigido& b, int idx, float rapidez) {
    if (rapidez > 1.5f && tiempo - b.tUltimoImpacto > 0.15f) {
        eventos.push_back({EF_IMPACTO, b.pos, rapidez * std::sqrt(b.masa), idx});
        b.tUltimoImpacto = tiempo;
    }
}

// ---------------------------------------------------------------------
//  Paso de simulación (Euler semi-implícito):
//     v(n+1) = v(n) + a(n)·Δt ;   x(n+1) = x(n) + v(n+1)·Δt
//  El edificio es el marco de referencia: cada cuerpo siente -m·a_g(t).
// ---------------------------------------------------------------------
void MundoFisico::paso(const Vec3& aSuelo) {
    tiempo += dt;
    paresAmplios = paresEstrechos = contactos = subpasos = 0;

    const Vec3  aIn(-aSuelo.x, 0, -aSuelo.z);       // aceleración inercial horizontal
    const float gEff = GRAV + aSuelo.y;              // gravedad efectiva (componente vertical)
    const float aH = longitudXZ(aIn);

    for (int i = 0; i < (int)cuerpos.size(); ++i) {
        CuerpoRigido& b = cuerpos[i];
        if (!b.activo) continue;

        // ---- despertar cuerpos dormidos si el sismo puede moverlos ----
        if (b.dormido) {
            bool despertar = aH > 0.85f * b.mu * gEff;
            if (b.puedeVolcar && !b.volcado) {
                float rx = std::fabs(aIn.x) / (gEff * b.mitad.x / b.mitad.y);
                float rz = std::fabs(aIn.z) / (gEff * b.mitad.z / b.mitad.y);
                if (std::max(rx, rz) > 0.95f) despertar = true;
            }
            if (b.soporte >= 0 && b.soporte < (int)cuerpos.size()) {
                const CuerpoRigido& s = cuerpos[b.soporte];
                if (!s.dormido && (longitud(s.vel) > 0.05f || !s.activo)) despertar = true;
            }
            if (!despertar) continue;
            b.dormido = false; b.tQuieto = 0;
        }

        // ---- balanceo / vuelco (objetos esbeltos apoyados en el piso) ----
        if (b.puedeVolcar && !b.volcado && (b.ejeVuelco != 0 || (b.apoyado && b.soporte == -1))) {
            if (actualizarVuelco(b, i, aIn, gEff)) continue;
        }

        // ---- fricción de Coulomb con el soporte (adherencia / deslizamiento) ----
        if (b.apoyado) {
            Vec3 vS = (b.soporte >= 0) ? b.velSoporte : Vec3();
            Vec3 vRel(b.vel.x - vS.x, 0, b.vel.z - vS.z);
            float lim  = b.mu * gEff;                 // adherencia: fricción estática máxima μs·g
            float limK = lim * b.factorCinetico;      // deslizamiento: fricción cinética μk·g
            float vr = longitudXZ(vRel);
            bool adherido = false;
            Vec3 a;
            if (vr < 1e-3f) {
                if (aH <= lim) adherido = true;       // a ≤ μs·g → el objeto no desliza
                else a = aIn - normalizar(aIn) * limK;// vence la fricción estática y empieza a deslizar
            } else {
                a = aIn - vRel * (limK / vr);         // fricción cinética opuesta a la velocidad relativa
            }
            if (adherido) {
                b.vel.x = vS.x; b.vel.z = vS.z;
            } else {
                Vec3 nuevo = vRel + a * dt;
                if (vr >= 1e-3f && punto(nuevo, vRel) < 0 && aH <= lim) nuevo = Vec3();
                b.vel.x = vS.x + nuevo.x; b.vel.z = vS.z + nuevo.z;
            }
        } else {
            b.vel.x += aIn.x * dt;
            b.vel.z += aIn.z * dt;
        }
        b.vel.y -= gEff * dt;

        // ---- integración con detección continua por subpasos (anti efecto túnel) ----
        int n = 1;
        if (ccd) {
            float lim = 0.5f * std::min(b.semiejeMin(), semiEspesorMinEstatico);
            lim = std::max(lim, 1e-3f);
            n = (int)std::ceil(longitud(b.vel) * dt / lim);
            n = std::max(1, std::min(n, 64));
        }
        subpasos += n;
        b.apoyado = false; b.soporte = -1;
        bool arriba = false;
        float h = dt / n;
        for (int k = 0; k < n; ++k) {
            b.pos += b.vel * h;
            resolverEstaticos(b, i, arriba);
        }
        if (arriba) { b.apoyado = true; b.soporte = -1; b.velSoporte = Vec3(); }
    }

    resolverPares();

    // ---- cuerpos dormidos (sleeping) ----
    for (auto& b : cuerpos) {
        if (!b.activo || b.dormido) continue;
        if (b.ejeVuelco != 0 && !b.volcado) { b.tQuieto = 0; continue; }
        if (b.apoyado && longitud(b.vel) < 0.05f) {
            b.tQuieto += dt;
            if (b.tQuieto > 0.6f) { b.dormido = true; b.vel = Vec3(); }
        } else b.tQuieto = 0;
    }
}

// Colisión contra el suelo (y = 0) y los sólidos estáticos: separación por el eje de
// mínima penetración y reflexión de la velocidad normal con restitución.
void MundoFisico::resolverEstaticos(CuerpoRigido& b, int idx, bool& arriba) {
    if (sueloActivo && b.pos.y - b.mitad.y < 0) {
        b.pos.y = b.mitad.y;
        if (b.vel.y < 0) {
            float v = -b.vel.y;
            impacto(b, idx, v);
            b.vel.y = (v > 1.2f) ? v * b.rest : 0;
        }
        arriba = true; b.contactoEstatico = true; ++contactos;
    }
    for (const AABB& s : estaticos) {
        AABB c = b.caja();
        if (!c.intersecta(s)) continue;
        float ox1 = c.max.x - s.min.x, ox2 = s.max.x - c.min.x;
        float oy1 = c.max.y - s.min.y, oy2 = s.max.y - c.min.y;
        float oz1 = c.max.z - s.min.z, oz2 = s.max.z - c.min.z;
        float ox = std::min(ox1, ox2), oy = std::min(oy1, oy2), oz = std::min(oz1, oz2);
        float sx = ox1 < ox2 ? -1.f : 1.f, sy = oy1 < oy2 ? -1.f : 1.f, sz = oz1 < oz2 ? -1.f : 1.f;
        if (ox <= oy && ox <= oz) {
            b.pos.x += sx * ox;
            if (b.vel.x * sx < 0) b.vel.x = -b.vel.x * b.rest;
        } else if (oy <= oz) {
            b.pos.y += sy * oy;
            if (b.vel.y * sy < 0) {
                float v = std::fabs(b.vel.y);
                if (sy > 0) impacto(b, idx, v);
                b.vel.y = (v > 1.2f) ? sy * v * b.rest : 0;
            }
            if (sy > 0) arriba = true;
        } else {
            b.pos.z += sz * oz;
            if (b.vel.z * sz < 0) b.vel.z = -b.vel.z * b.rest;
        }
        b.contactoEstatico = true; ++contactos;
    }
}

// Fase amplia: barrido y poda (sweep and prune) sobre el eje X
void MundoFisico::resolverPares() {
    std::vector<int> orden;
    orden.reserve(cuerpos.size());
    for (int i = 0; i < (int)cuerpos.size(); ++i) if (cuerpos[i].activo) orden.push_back(i);
    std::sort(orden.begin(), orden.end(), [&](int a, int b) {
        return cuerpos[a].pos.x - cuerpos[a].mitad.x < cuerpos[b].pos.x - cuerpos[b].mitad.x;
    });
    for (size_t a = 0; a < orden.size(); ++a) {
        int ia = orden[a];
        float maxX = cuerpos[ia].pos.x + cuerpos[ia].mitad.x;
        for (size_t b = a + 1; b < orden.size(); ++b) {
            int ib = orden[b];
            if (cuerpos[ib].pos.x - cuerpos[ib].mitad.x > maxX) break;
            ++paresAmplios;
            if (cuerpos[ia].dormido && cuerpos[ib].dormido) continue;
            if (cuerpos[ia].caja().intersecta(cuerpos[ib].caja())) {
                ++paresEstrechos;
                resolverPar(ia, ib);
            }
        }
    }
}

// Fase estrecha + respuesta: impulso normal con restitución y fricción de Coulomb
void MundoFisico::resolverPar(int ia, int ib) {
    CuerpoRigido& A = cuerpos[ia];
    CuerpoRigido& B = cuerpos[ib];
    AABB ca = A.caja(), cb = B.caja();
    float o[3] = {
        std::min(ca.max.x - cb.min.x, cb.max.x - ca.min.x),
        std::min(ca.max.y - cb.min.y, cb.max.y - ca.min.y),
        std::min(ca.max.z - cb.min.z, cb.max.z - ca.min.z)};
    int eje = 0;
    if (o[1] < o[eje]) eje = 1;
    if (o[2] < o[eje]) eje = 2;
    Vec3 d = A.pos - B.pos;
    Vec3 n;
    if (eje == 0) n = Vec3(signo(d.x), 0, 0);
    else if (eje == 1) n = Vec3(0, signo(d.y), 0);
    else n = Vec3(0, 0, signo(d.z));

    Vec3 vr = A.vel - B.vel;
    float vn = punto(vr, n);

    // masas inversas: los cuerpos que se balancean actúan como inamovibles
    float iA = (A.ejeVuelco != 0 && !A.volcado) ? 0.f : 1.f / A.masa;
    float iB = (B.ejeVuelco != 0 && !B.volcado) ? 0.f : 1.f / B.masa;
    if (A.dormido) { if (std::fabs(vn) > 0.3f) A.dormido = false; else iA = 0; }
    if (B.dormido) { if (std::fabs(vn) > 0.3f) B.dormido = false; else iB = 0; }
    if (eje == 1) {                       // apilamiento: el de abajo apoyado no se hunde
        if (n.y > 0 && B.apoyado) iB = 0;
        if (n.y < 0 && A.apoyado) iA = 0;
    }
    float suma = iA + iB;
    if (suma <= 0) return;

    float pen = o[eje];
    A.pos += n * (pen * iA / suma);
    B.pos -= n * (pen * iB / suma);

    if (vn < 0) {
        float e = std::min(A.rest, B.rest);
        if (-vn < 1.0f) e = 0;
        float j = -(1 + e) * vn / suma;
        A.vel += n * (j * iA);
        B.vel -= n * (j * iB);
        Vec3 vt = vr - n * vn;                         // fricción tangencial
        float lt = longitud(vt);
        if (lt > 1e-4f) {
            float mu = std::sqrt(A.mu * B.mu);
            float jt = std::min(lt / suma, mu * j);     // |ft| ≤ μ·fn
            Vec3 t = vt / lt;
            A.vel -= t * (jt * iA);
            B.vel += t * (jt * iB);
        }
        impacto(n.y > 0 ? A : B, n.y > 0 ? ia : ib, -vn);
    }
    if (eje == 1) {
        CuerpoRigido& arriba = (n.y > 0) ? A : B;
        int abajo = (n.y > 0) ? ib : ia;
        arriba.apoyado = true;
        arriba.soporte = abajo;
        arriba.velSoporte = cuerpos[abajo].vel;
    }
    ++contactos;
}

// ---------------------------------------------------------------------
//  Bloque rígido sobre base móvil (Housner): gira alrededor de una arista.
//  θ'' = 3/(4R)·[ a·cos(α-θ) - g·sin(α-θ) ],  R = √(b²+h²), α = atan(b/h)
//  Empieza a balancearse cuando a/g > b/h = B/H. Vuelca si θ llega a 90°.
// ---------------------------------------------------------------------
bool MundoFisico::actualizarVuelco(CuerpoRigido& b, int idx, const Vec3& aIn, float gEff) {
    if (b.ejeVuelco == 0) {
        float rx = std::fabs(aIn.x) / (gEff * b.mitad.x / b.mitad.y);
        float rz = std::fabs(aIn.z) / (gEff * b.mitad.z / b.mitad.y);
        if (std::max(rx, rz) <= 1.0f) return false;      // umbral a/g > B/H no alcanzado
        b.ejeVuelco = (rx >= rz) ? 1 : 2;
        b.signoVuelco = signo(b.ejeVuelco == 1 ? aIn.x : aIn.z);
        b.theta = 0; b.omega = 0;
        b.mitadOriginal = b.mitad;
        b.vel = Vec3();
        b.pivote = b.pos + (b.ejeVuelco == 1 ? Vec3(b.signoVuelco * b.mitad.x, -b.mitad.y, 0)
                                             : Vec3(0, -b.mitad.y, b.signoVuelco * b.mitad.z));
    }
    const Vec3& m = b.mitadOriginal;
    float bb = (b.ejeVuelco == 1) ? m.x : m.z, h = m.y;
    float R = std::sqrt(bb * bb + h * h), alfa = std::atan2(bb, h);
    float as = ((b.ejeVuelco == 1) ? aIn.x : aIn.z) * b.signoVuelco;
    float acc = 0.75f / R * (as * std::cos(alfa - b.theta) - gEff * std::sin(alfa - b.theta));
    b.omega += acc * dt;
    b.theta += b.omega * dt;

    if (b.theta <= 0) {                     // impacto contra el piso: cambia de arista
        b.theta = 0;
        if (b.omega < 0) {
            // coeficiente de restitución de Housner (1963): r = 1 - 1.5·sin²α
            float w = -b.omega * (1.0f - 1.5f * std::sin(alfa) * std::sin(alfa)) * 0.97f;
            if (w > 0.6f) impacto(b, idx, w * R * 3.0f);
            b.signoVuelco = -b.signoVuelco;
            b.pivote = b.pos + (b.ejeVuelco == 1 ? Vec3(b.signoVuelco * m.x, -m.y, 0)
                                                 : Vec3(0, -m.y, b.signoVuelco * m.z));
            b.omega = w;
        }
        if (b.omega < 0.08f) { b.omega = 0; b.ejeVuelco = 0; return true; }
    }
    if (b.tipo == T_ESTANTE && !b.objetosSoltados && b.theta > 0.30f) {
        b.objetosSoltados = true;
        eventos.push_back({EF_SUELTA_OBJETOS, b.pos, b.theta, idx});
    }
    if (b.theta >= PI_F * 0.5f) completarVuelco(b, idx);
    return true;
}

void MundoFisico::completarVuelco(CuerpoRigido& b, int idx) {
    const Vec3 m = b.mitadOriginal;
    float s = b.signoVuelco;
    if (b.ejeVuelco == 1) {
        b.mitad = Vec3(m.y, m.x, m.z);
        b.pos = Vec3(b.pivote.x + s * m.y, b.pivote.y + m.x, b.pos.z);
        b.vel = Vec3(0.5f * s, 0, 0);
    } else {
        b.mitad = Vec3(m.x, m.z, m.y);
        b.pos = Vec3(b.pos.x, b.pivote.y + m.z, b.pivote.z + s * m.y);
        b.vel = Vec3(0, 0, 0.5f * s);
    }
    b.theta = PI_F * 0.5f;
    b.omega = 0;
    b.volcado = true;
    b.apoyado = false;
    eventos.push_back({EF_VUELCO, b.pos, b.masa, idx});
}

// Persona (cilindro) contra muros y obstáculos, en el plano XZ
float MundoFisico::alturaSuelo(const Vec3& p, float r, float hastaY) const {
    float y = terreno ? terreno->altura(p.x, p.z) : 0.0f;
    for (const CuerpoRigido& b : cuerpos) {
        if (!b.activo) continue;
        AABB c = b.caja();
        if (c.max.y > hastaY || c.max.y <= y) continue;
        float cx = limitar(p.x, c.min.x, c.max.x), cz = limitar(p.z, c.min.z, c.max.z);
        float dx = p.x - cx, dz = p.z - cz;
        if (dx * dx + dz * dz < r * r * 0.36f) y = c.max.y;     // el centro del pie debe quedar encima
    }
    return y;
}

void MundoFisico::contenerCuerpo(Vec3& pos, const Vec3& frente, float alto, float alcanceCabeza, bool hombros,
                                 float radioTronco, float pasoMax) const {
    Vec3 f(frente.x, 0, frente.z);
    float L = longitudXZ(f);
    if (L < 1e-4f) return;
    f = f / L;
    const Vec3 lat(-f.z, 0, f.x);
    struct Punto { Vec3 off; float r; } pts[3];
    int n = 0;
    if (alcanceCabeza > 0) pts[n++] = {f * alcanceCabeza, 0.16f};
    if (hombros) { pts[n++] = {lat * 0.15f, 0.15f}; pts[n++] = {lat * -0.15f, 0.15f}; }
    // solo la parte alta del cuerpo (la de abajo ya la cubre el tronco y deja trepar escombros)
    const float y0 = pos.y + alto * 0.4f, h = alto * 0.6f;
    // relajación: tronco y extremidades se ajustan juntos hasta que nada toca
    // (en una esquina el tronco y la cabeza empujan en sentidos distintos)
    for (int it = 0; it < 16; ++it) {
        float mov = 0;
        for (int k = 0; k < n; ++k) {
            // se barre la extremidad desde el centro del cuerpo hacia afuera, en pasos
            // cortos: así nunca queda "del otro lado" de un muro delgado
            const Vec3 meta = pos + pts[k].off;
            const int pasos = std::max(1, (int)std::ceil(longitudXZ(pts[k].off) / 0.06f));
            Vec3 q = pos;
            for (int t = 1; t <= pasos; ++t) {
                q += pts[k].off * (1.0f / pasos);
                colisionCirculo(q, pts[k].r, h, y0, 0.0f);
            }
            pos.x += q.x - meta.x;
            pos.z += q.z - meta.z;
            mov += distanciaXZ(q, meta);
        }
        Vec3 b = pos;
        colisionCirculo(b, radioTronco, alto, pos.y, pasoMax);
        mov += distanciaXZ(b, pos);
        pos.x = b.x; pos.z = b.z;
        if (mov < 1e-4f) break;
    }
}

int MundoFisico::colisionCirculo(Vec3& p, float r, float alto, float pieY, float pasoMax) const {
    int res = -2;
    auto empujar = [&](const AABB& s) -> bool {
        float cx = limitar(p.x, s.min.x, s.max.x), cz = limitar(p.z, s.min.z, s.max.z);
        float dx = p.x - cx, dz = p.z - cz, d2 = dx * dx + dz * dz;
        if (d2 >= r * r) return false;
        if (d2 > 1e-8f) {
            float d = std::sqrt(d2);
            p.x = cx + dx / d * r; p.z = cz + dz / d * r;
        } else {
            float l = p.x - s.min.x, rr = s.max.x - p.x, f = p.z - s.min.z, bk = s.max.z - p.z;
            float m = std::min(std::min(l, rr), std::min(f, bk));
            if (m == l) p.x = s.min.x - r; else if (m == rr) p.x = s.max.x + r;
            else if (m == f) p.z = s.min.z - r; else p.z = s.max.z + r;
        }
        return true;
    };
    for (const AABB& s : estaticos) {
        if (s.max.y < pieY + 0.2f || s.min.y > pieY + alto) continue;   // los dinteles de puertas no bloquean
        if (empujar(s) && res == -2) res = -1;
    }
    for (const AABB& s : obstaculosPersonas) {
        if (s.max.y < pieY + pasoMax || s.min.y > pieY + alto) continue;
        if (empujar(s) && res == -2) res = -1;
    }
    for (int i = 0; i < (int)cuerpos.size(); ++i) {
        const CuerpoRigido& b = cuerpos[i];
        if (!b.activo) continue;
        AABB c = b.caja();
        if (c.max.y < pieY + pasoMax || c.min.y > pieY + alto) continue;    // se pisa, o pasa por encima
        if (empujar(c)) res = i;
    }
    return res;
}
