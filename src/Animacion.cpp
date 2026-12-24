// =====================================================================
//  Animacion.cpp — Carga de esqueletos/clips con Assimp y skinning en CPU
// =====================================================================
#include "Animacion.h"
#ifndef SIN_ASSIMP
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#endif
#include "Cache.h"
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <functional>

// ---------------------------------------------------------------------
//  Utilidades de conversión desde Assimp
// ---------------------------------------------------------------------
#ifndef SIN_ASSIMP
static Mat4 aMat4(const aiMatrix4x4& a) {          // Assimp guarda por filas
    Mat4 m;
    m.m[0] = a.a1; m.m[4] = a.a2; m.m[8]  = a.a3; m.m[12] = a.a4;
    m.m[1] = a.b1; m.m[5] = a.b2; m.m[9]  = a.b3; m.m[13] = a.b4;
    m.m[2] = a.c1; m.m[6] = a.c2; m.m[10] = a.c3; m.m[14] = a.c4;
    m.m[3] = a.d1; m.m[7] = a.d2; m.m[11] = a.d3; m.m[15] = a.d4;
    return m;
}
#endif

// Los nombres de huesos pueden traer prefijos distintos según el exportador
// ("mixamorig:Hips", "Armature|Hips"...): se comparan sin prefijo.
static std::string sinPrefijo(const std::string& n) {
    size_t p = n.find_last_of(":|");
    return p == std::string::npos ? n : n.substr(p + 1);
}

int ModeloAnimado::buscarNodo(const std::string& n) const {
    for (int i = 0; i < (int)nodos.size(); ++i) if (nodos[i].nombre == n) return i;
    std::string b = sinPrefijo(n);
    for (int i = 0; i < (int)nodos.size(); ++i) if (sinPrefijo(nodos[i].nombre) == b) return i;
    return -1;
}

int ModeloAnimado::clip(const std::string& n) const {
    for (int i = 0; i < (int)clips.size(); ++i) if (clips[i].nombre == n) return i;
    return -1;
}

float ModeloAnimado::duracion(int c) const { return (c >= 0 && c < (int)clips.size()) ? clips[c].duracion : 0.0f; }

float ModeloAnimado::instanteCaderaMinima(int c) const {
    if (c < 0 || c >= (int)clips.size() || nodoCadera < 0) return 0;
    for (const Canal& ca : clips[c].canales) {
        if (ca.nodo != nodoCadera || ca.vp.empty()) continue;
        size_t k = 0;
        for (size_t i = 1; i < ca.vp.size(); ++i)          // altura medida sobre la vertical del rig
            if (punto(ca.vp[i], arribaCadera) < punto(ca.vp[k], arribaCadera)) k = i;
        return ca.tp[k];
    }
    return clips[c].duracion * 0.5f;
}

// Lee las animaciones de una escena y las agrega como clips
#ifndef SIN_ASSIMP
static void leerClips(const aiScene* esc, const std::string& nombreForzado,
                      const std::function<int(const std::string&)>& nodo,
                      std::function<void(const std::string&, float, std::vector<int>&,
                                         std::vector<const aiNodeAnim*>&, float)> agregar) {
    for (unsigned a = 0; a < esc->mNumAnimations; ++a) {
        const aiAnimation* an = esc->mAnimations[a];
        float tps = an->mTicksPerSecond > 0 ? (float)an->mTicksPerSecond : 25.0f;
        std::vector<int> idx;
        std::vector<const aiNodeAnim*> canales;
        for (unsigned c = 0; c < an->mNumChannels; ++c) {
            int n = nodo(an->mChannels[c]->mNodeName.C_Str());
            if (n < 0) continue;
            idx.push_back(n);
            canales.push_back(an->mChannels[c]);
        }
        std::string nombre = nombreForzado.empty() ? std::string(an->mName.C_Str()) : nombreForzado;
        if (!nombreForzado.empty() && esc->mNumAnimations > 1) nombre += "_" + std::to_string(a);
        agregar(nombre, (float)an->mDuration / tps, idx, canales, tps);
    }
}

int ModeloAnimado::cargarClips(const std::string& ruta, const std::string& nombreClip) {
    const aiScene* esc = aiImportFile(ruta.c_str(), aiProcess_ValidateDataStructure);
    if (!esc) { std::printf("[Animación] No se pudo cargar '%s': %s\n", ruta.c_str(), aiGetErrorString()); return 0; }
    int antes = (int)clips.size();
    leerClips(esc, nombreClip, [&](const std::string& n) { return buscarNodo(n); },
        [&](const std::string& nombre, float dur, std::vector<int>& idx, std::vector<const aiNodeAnim*>& can, float tps) {
            Clip c;
            c.nombre = nombre;
            c.duracion = std::max(dur, 1e-3f);
            for (size_t k = 0; k < can.size(); ++k) {
                Canal ca;
                ca.nodo = idx[k];
                const aiNodeAnim* na = can[k];
                for (unsigned i = 0; i < na->mNumPositionKeys; ++i) {
                    ca.tp.push_back((float)na->mPositionKeys[i].mTime / tps);
                    const aiVector3D& v = na->mPositionKeys[i].mValue;
                    ca.vp.push_back(Vec3(v.x, v.y, v.z));
                }
                for (unsigned i = 0; i < na->mNumRotationKeys; ++i) {
                    ca.tq.push_back((float)na->mRotationKeys[i].mTime / tps);
                    const aiQuaternion& q = na->mRotationKeys[i].mValue;
                    ca.vq.push_back(Quat(q.w, q.x, q.y, q.z));
                }
                for (unsigned i = 0; i < na->mNumScalingKeys; ++i) {
                    ca.ts.push_back((float)na->mScalingKeys[i].mTime / tps);
                    const aiVector3D& v = na->mScalingKeys[i].mValue;
                    ca.vs.push_back(Vec3(v.x, v.y, v.z));
                }
                c.canales.push_back(std::move(ca));
            }
            clips.push_back(std::move(c));
        });
    aiReleaseImport(esc);
    return (int)clips.size() - antes;
}

// ---------------------------------------------------------------------
//  Carga del modelo: nodos, huesos, vértices con influencias y texturas
// ---------------------------------------------------------------------
#else
int ModeloAnimado::cargarClips(const std::string&, const std::string&) { return 0; }   // la web usa el horneado
#endif

bool ModeloAnimado::cargar(Renderizador& r, const std::string& ruta, float alturaDeseada) {
#ifdef SIN_ASSIMP
    (void)alturaDeseada;
    return cargarHorneado(r, ruta);
#else
    const aiScene* esc = aiImportFile(ruta.c_str(), aiProcess_Triangulate | aiProcess_GenSmoothNormals |
                                                    aiProcess_LimitBoneWeights | aiProcess_JoinIdenticalVertices);
    if (!esc || !esc->mRootNode || !esc->mNumMeshes) {
        std::printf("[Animación] No se pudo cargar '%s': %s\n", ruta.c_str(), aiGetErrorString());
        return false;
    }
    nombre = std::filesystem::path(ruta).stem().string();
    const std::string carpeta = std::filesystem::path(ruta).parent_path().string();

    // ---- jerarquía de nodos (TRS de la pose de enlace) ----
    nodos.clear();
    std::vector<const aiNode*> pila;
    std::function<void(const aiNode*, int)> recorrer = [&](const aiNode* n, int padre) {
        Nodo nd;
        nd.nombre = n->mName.C_Str();
        nd.padre = padre;
        aiVector3D s, t;
        aiQuaternion q;
        n->mTransformation.Decompose(s, q, t);
        nd.t = Vec3(t.x, t.y, t.z); nd.q = Quat(q.w, q.x, q.y, q.z); nd.s = Vec3(s.x, s.y, s.z);
        int yo = (int)nodos.size();
        nodos.push_back(nd);
        pila.push_back(n);
        for (unsigned c = 0; c < n->mNumChildren; ++c) recorrer(n->mChildren[c], yo);
    };
    recorrer(esc->mRootNode, -1);

    // ---- mallas: cada una se asocia al nodo que la contiene ----
    std::vector<int> nodoDeMalla(esc->mNumMeshes, 0);
    for (int i = 0; i < (int)pila.size(); ++i)
        for (unsigned k = 0; k < pila[i]->mNumMeshes; ++k) nodoDeMalla[pila[i]->mMeshes[k]] = i;

    pos.clear(); nor.clear(); uv.clear(); idx4.clear(); peso4.clear(); nodoRigido.clear(); indices.clear();
    huesos.clear(); subs.clear(); imagenesSub.clear();
    for (unsigned mat = 0; mat < esc->mNumMaterials; ++mat) {
        Sub sub;
        std::vector<unsigned char> img;
        sub.primero = (int)indices.size();
        bool texLista = false;
        for (unsigned mi = 0; mi < esc->mNumMeshes; ++mi) {
            const aiMesh* me = esc->mMeshes[mi];
            if (me->mMaterialIndex != mat) continue;
            const aiMaterial* material = esc->mMaterials[mat];
            if (!texLista) {
                texLista = true;
                aiColor4D col(1, 1, 1, 1);
                if (aiGetMaterialColor(material, AI_MATKEY_BASE_COLOR, &col) != AI_SUCCESS)
                    aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &col);
                sub.color = Vec3(col.r, col.g, col.b);
                aiString tr;
                if (me->mTextureCoords[0] &&
                    (aiGetMaterialTexture(material, aiTextureType_BASE_COLOR, 0, &tr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == AI_SUCCESS ||
                     aiGetMaterialTexture(material, aiTextureType_DIFFUSE, 0, &tr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == AI_SUCCESS)) {
                    const char* p = tr.C_Str();
                    const aiTexture* emb = nullptr;
                    if (p[0] == '*') { int k = std::atoi(p + 1); if (k >= 0 && k < (int)esc->mNumTextures) emb = esc->mTextures[k]; }
                    if (emb && emb->mHeight == 0) {
                        const unsigned char* d = reinterpret_cast<const unsigned char*>(emb->pcData);
                        sub.tex = r.cargarTexturaMemoria(d, (int)emb->mWidth, 1024);
                        if (!g_carpetaHorno.empty()) img.assign(d, d + emb->mWidth);
                    } else if (!emb) {
                        sub.tex = r.cargarTextura(carpeta + "/" + p, 1024);
                        if (!g_carpetaHorno.empty()) leerArchivo(carpeta + "/" + p, img);
                    }
                }
            }
            unsigned base = (unsigned)pos.size();
            for (unsigned v = 0; v < me->mNumVertices; ++v) {
                pos.push_back(Vec3(me->mVertices[v].x, me->mVertices[v].y, me->mVertices[v].z));
                aiVector3D n = me->mNormals ? me->mNormals[v] : aiVector3D(0, 1, 0);
                nor.push_back(Vec3(n.x, n.y, n.z));
                if (me->mTextureCoords[0]) { uv.push_back(me->mTextureCoords[0][v].x); uv.push_back(me->mTextureCoords[0][v].y); }
                else { uv.push_back(0); uv.push_back(0); }
                for (int k = 0; k < 4; ++k) { idx4.push_back(-1); peso4.push_back(0); }
                nodoRigido.push_back(me->mNumBones ? -1 : nodoDeMalla[mi]);
            }
            // influencias de los huesos (se guardan las 4 mayores)
            for (unsigned b = 0; b < me->mNumBones; ++b) {
                const aiBone* hb = me->mBones[b];
                int nodo = buscarNodo(hb->mName.C_Str());
                if (nodo < 0) continue;
                int h = -1;
                for (int k = 0; k < (int)huesos.size(); ++k) if (huesos[k].nodo == nodo) { h = k; break; }
                if (h < 0) { h = (int)huesos.size(); huesos.push_back({nodo, aMat4(hb->mOffsetMatrix)}); }
                for (unsigned w = 0; w < hb->mNumWeights; ++w) {
                    unsigned v = base + hb->mWeights[w].mVertexId;
                    float pw = hb->mWeights[w].mWeight;
                    int menor = 0;
                    for (int k = 1; k < 4; ++k) if (peso4[v * 4 + k] < peso4[v * 4 + menor]) menor = k;
                    if (pw > peso4[v * 4 + menor]) { peso4[v * 4 + menor] = pw; idx4[v * 4 + menor] = h; }
                }
            }
            for (unsigned f = 0; f < me->mNumFaces; ++f)
                if (me->mFaces[f].mNumIndices == 3)
                    for (int k = 0; k < 3; ++k) indices.push_back(base + me->mFaces[f].mIndices[k]);
        }
        sub.cantidad = (int)indices.size() - sub.primero;
        if (sub.cantidad > 0) { subs.push_back(sub); imagenesSub.push_back(sub.tex ? img : std::vector<unsigned char>()); }
    }
    // normaliza los pesos
    for (size_t v = 0; v < pos.size(); ++v) {
        float s = 0;
        for (int k = 0; k < 4; ++k) s += peso4[v * 4 + k];
        if (s > 1e-6f) for (int k = 0; k < 4; ++k) peso4[v * 4 + k] /= s;
    }
    triangulos = (int)indices.size() / 3;

    // ---- raíz del esqueleto: el hueso cuyo padre no es hueso ----
    nodoCadera = -1;
    for (const Hueso& h : huesos) {
        bool padreEsHueso = false;
        int p = nodos[h.nodo].padre;
        for (const Hueso& o : huesos) if (o.nodo == p) padreEsHueso = true;
        if (!padreEsHueso) { nodoCadera = h.nodo; break; }
    }

    // ---- zonas del cuerpo: la cadera y las piernas forman la mitad inferior ----
    auto esPierna = [](std::string n) {
        for (auto& ch : n) ch = (char)std::tolower((unsigned char)ch);
        return n.find("upleg") != std::string::npos || n.find("thigh") != std::string::npos ||
               n.find("leg") != std::string::npos || n.find("foot") != std::string::npos ||
               n.find("toe") != std::string::npos;
    };
    for (size_t i = 0; i < nodos.size(); ++i) {
        int p = nodos[i].padre;
        if ((int)i == nodoCadera || esPierna(nodos[i].nombre)) nodos[i].zona = PIERNAS;
        else if (p >= 0 && nodos[p].zona == PIERNAS && (int)p != nodoCadera) nodos[i].zona = PIERNAS;
        else nodos[i].zona = TRONCO;
    }

    // animaciones incluidas en el mismo archivo
    clips.clear();
    aiReleaseImport(esc);
    cargarClips(ruta);

    // ---- vertical en el espacio del padre de la cadera ----
    // (en rigs de Mixamo el nodo del esqueleto está rotado 90° y escalado ×0,01:
    //  la vertical no es el eje y local de la cadera)
    ajuste = Mat4();
    std::vector<Mat4> global;
    if (nodoCadera >= 0) {
        caderaRef = nodos[nodoCadera].t;
        calcularPose({}, global);
        int p = nodos[nodoCadera].padre;
        if (p >= 0) arribaCadera = normalizar(Vec3(global[p].m[1], global[p].m[5], global[p].m[9]));
    }
    // ---- pose de referencia: el reposo (las animaciones de Mixamo miden la cadera
    //      desde el piso, no desde la pose de enlace) ----
    std::vector<Capa> referencia;
    int cRef = clip("reposo");
    if (cRef < 0 && !clips.empty()) cRef = 0;
    if (cRef >= 0 && nodoCadera >= 0) {
        std::vector<Vec3> T(nodos.size()), S(nodos.size());
        std::vector<Quat> Q(nodos.size());
        for (size_t i = 0; i < nodos.size(); ++i) { T[i] = nodos[i].t; Q[i] = nodos[i].q; S[i] = nodos[i].s; }
        muestrear(clips[cRef], 0.0f, T, Q, S);
        caderaRef = T[nodoCadera];
        referencia.push_back({cRef, 0.0f, 1.0f});
    }

    // ---- escala: altura en la pose de referencia → alturaDeseada, pies en y = 0 ----
    calcularPose(referencia, global);
    float yMin = 1e9f, yMax = -1e9f;
    for (size_t v = 0; v < pos.size(); ++v) {
        Vec3 p;
        if (nodoRigido[v] >= 0) p = global[nodoRigido[v]].punto(pos[v]);
        else {
            for (int k = 0; k < 4; ++k) {
                int h = idx4[v * 4 + k];
                if (h >= 0) p += (global[huesos[h].nodo] * huesos[h].inversaBind).punto(pos[v]) * peso4[v * 4 + k];
            }
        }
        yMin = std::min(yMin, p.y); yMax = std::max(yMax, p.y);
    }
    float alto = std::max(0.01f, yMax - yMin);
    float esc_ = alturaDeseada > 0 ? alturaDeseada / alto : 1.0f;
    altura = alto * esc_;
    ajuste = Mat4::trs(Vec3(0, -yMin * esc_, 0), Quat(), Vec3(esc_, esc_, esc_));

    if (!g_carpetaHorno.empty()) hornear(ruta);
    imagenesSub.clear();
    subirGPU();
    return true;
#endif
}

void ModeloAnimado::subirGPU() {
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
#ifdef __EMSCRIPTEN__
    // la emulación de WebGL dibuja con índices de 16 bits (todos los personajes tienen < 65 536 vértices)
    std::vector<unsigned short> i16(indices.begin(), indices.end());
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, i16.size() * sizeof(unsigned short), i16.data(), GL_STATIC_DRAW);
#else
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);
#endif
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    salida.resize(pos.size() * 8);
    std::printf("[Animación] '%s': %d triángulos, %d huesos, %d clips, altura %.2f m\n",
                nombre.c_str(), triangulos, (int)huesos.size(), (int)clips.size(), altura);
    for (const Clip& c : clips) std::printf("            clip '%s' (%.2f s)\n", c.nombre.c_str(), c.duracion);
}

// ---- modelo horneado: todo el estado ya procesado (formato "SANI") ----
static const uint32_t MAGIA_ANI = 0x494E4153u;
void ModeloAnimado::hornear(const std::string& ruta) const {
    Escritor E;
    E.val<uint32_t>(MAGIA_ANI);
    E.str(nombre); E.val(altura); E.val<int32_t>(triangulos);
    E.val<uint32_t>((uint32_t)nodos.size());
    for (const Nodo& n : nodos) { E.str(n.nombre); E.val<int32_t>(n.padre); E.v3(n.t); E.q(n.q); E.v3(n.s); E.val<int32_t>(n.zona); }
    E.val<uint32_t>((uint32_t)clips.size());
    for (const Clip& c : clips) {
        E.str(c.nombre); E.val(c.duracion);
        E.val<uint32_t>((uint32_t)c.canales.size());
        for (const Canal& k : c.canales) {
            E.val<int32_t>(k.nodo); E.vec(k.tp); E.vec(k.tq); E.vec(k.ts);
            E.val<uint32_t>((uint32_t)k.vp.size()); for (const Vec3& v : k.vp) E.v3(v);
            E.val<uint32_t>((uint32_t)k.vs.size()); for (const Vec3& v : k.vs) E.v3(v);
            E.val<uint32_t>((uint32_t)k.vq.size()); for (const Quat& q : k.vq) E.q(q);
        }
    }
    E.val<uint32_t>((uint32_t)huesos.size());
    for (const Hueso& h : huesos) { E.val<int32_t>(h.nodo); E.m4(h.inversaBind); }
    E.val<uint32_t>((uint32_t)subs.size());
    for (size_t k = 0; k < subs.size(); ++k) {
        E.val<int32_t>(subs[k].primero); E.val<int32_t>(subs[k].cantidad); E.v3(subs[k].color);
        std::vector<unsigned char> img = k < imagenesSub.size() ? imagenesSub[k] : std::vector<unsigned char>();
        Renderizador::optimizarImagen(img, 1024, 1024);     // personajes: se ven de cerca
        E.bytes(img.data(), img.size());
    }
    E.val<int32_t>(nodoCadera); E.v3(arribaCadera); E.v3(caderaRef); E.m4(ajuste);
    E.val<uint32_t>((uint32_t)pos.size()); for (const Vec3& v : pos) E.v3(v);
    E.val<uint32_t>((uint32_t)nor.size()); for (const Vec3& v : nor) E.v3(v);
    E.vec(uv); E.vec(idx4); E.vec(peso4); E.vec(nodoRigido); E.vec(indices);
    E.guardar(rutaHorno(ruta));
}

bool ModeloAnimado::cargarHorneado(Renderizador& r, const std::string& ruta) {
    Lector L;
    if (!L.abrir(rutaHorno(ruta)) || L.val<uint32_t>() != MAGIA_ANI) {
        std::printf("[Animación] Falta el horneado de '%s'\n", ruta.c_str());
        return false;
    }
    nombre = L.str(); altura = L.val<float>(); triangulos = L.val<int32_t>();
    nodos.resize(L.val<uint32_t>());
    for (Nodo& n : nodos) { n.nombre = L.str(); n.padre = L.val<int32_t>(); n.t = L.v3(); n.q = L.q(); n.s = L.v3(); n.zona = L.val<int32_t>(); }
    clips.resize(L.val<uint32_t>());
    for (Clip& c : clips) {
        c.nombre = L.str(); c.duracion = L.val<float>();
        c.canales.resize(L.val<uint32_t>());
        for (Canal& k : c.canales) {
            k.nodo = L.val<int32_t>(); k.tp = L.vec<float>(); k.tq = L.vec<float>(); k.ts = L.vec<float>();
            k.vp.resize(L.val<uint32_t>()); for (Vec3& v : k.vp) v = L.v3();
            k.vs.resize(L.val<uint32_t>()); for (Vec3& v : k.vs) v = L.v3();
            k.vq.resize(L.val<uint32_t>()); for (Quat& q : k.vq) q = L.q();
        }
        if (!L.ok) break;
    }
    huesos.resize(L.val<uint32_t>());
    for (Hueso& h : huesos) { h.nodo = L.val<int32_t>(); h.inversaBind = L.m4(); }
    subs.resize(L.val<uint32_t>());
    for (Sub& s : subs) {
        s.primero = L.val<int32_t>(); s.cantidad = L.val<int32_t>(); s.color = L.v3();
        std::vector<unsigned char> img = L.bytes();
        s.tex = img.empty() ? 0 : r.cargarTexturaMemoria(img.data(), (int)img.size(), 1024);
    }
    nodoCadera = L.val<int32_t>(); arribaCadera = L.v3(); caderaRef = L.v3(); ajuste = L.m4();
    pos.resize(L.val<uint32_t>()); for (Vec3& v : pos) v = L.v3();
    nor.resize(L.val<uint32_t>()); for (Vec3& v : nor) v = L.v3();
    uv = L.vec<float>(); idx4 = L.vec<int>(); peso4 = L.vec<float>(); nodoRigido = L.vec<int>(); indices = L.vec<unsigned>();
    if (!L.ok) { std::printf("[Animación] Horneado dañado: %s\n", ruta.c_str()); return false; }
    subirGPU();
    return true;
}

// ---------------------------------------------------------------------
//  Muestreo de un clip en el instante t (bucle)
// ---------------------------------------------------------------------
template <typename T, typename F>
static T claveEn(const std::vector<float>& ts, const std::vector<T>& vs, float t, F interp) {
    if (vs.size() == 1 || t <= ts.front()) return vs.front();
    if (t >= ts.back()) return vs.back();
    size_t i = std::upper_bound(ts.begin(), ts.end(), t) - ts.begin();
    float a = ts[i - 1], b = ts[i];
    float u = b > a ? (t - a) / (b - a) : 0.0f;
    return interp(vs[i - 1], vs[i], u);
}

void ModeloAnimado::muestrear(const Clip& c, float t, std::vector<Vec3>& T, std::vector<Quat>& Q, std::vector<Vec3>& S) const {
    for (const Canal& ca : c.canales) {
        if (!ca.vp.empty()) T[ca.nodo] = claveEn(ca.tp, ca.vp, t, [](const Vec3& a, const Vec3& b, float u) { return a + (b - a) * u; });
        if (!ca.vq.empty()) Q[ca.nodo] = claveEn(ca.tq, ca.vq, t, [](const Quat& a, const Quat& b, float u) { return slerp(a, b, u); });
        if (!ca.vs.empty()) S[ca.nodo] = claveEn(ca.ts, ca.vs, t, [](const Vec3& a, const Vec3& b, float u) { return a + (b - a) * u; });
    }
}

// Mezcla ponderada de capas → matrices globales de cada nodo
void ModeloAnimado::calcularPose(const std::vector<Capa>& capas, std::vector<Mat4>& global) const {
    const size_t N = nodos.size();
    std::vector<Vec3> T(N), S(N);
    std::vector<Quat> Q(N);
    for (size_t i = 0; i < N; ++i) { T[i] = nodos[i].t; Q[i] = nodos[i].q; S[i] = nodos[i].s; }
    if (nodoCadera >= 0) T[nodoCadera] = caderaRef;
    float acumulado = 0;
    std::vector<Vec3> t2(N), s2(N);
    std::vector<Quat> q2(N);
    for (const Capa& cp : capas) {
        if (cp.clip < 0 || cp.clip >= (int)clips.size() || cp.peso <= 1e-4f) continue;
        for (size_t i = 0; i < N; ++i) { t2[i] = nodos[i].t; q2[i] = nodos[i].q; s2[i] = nodos[i].s; }
        if (nodoCadera >= 0) t2[nodoCadera] = caderaRef;    // clips sin traslación de cadera
        const Clip& c = clips[cp.clip];
        float t = std::fmod(std::max(0.0f, cp.t), c.duracion + 1e-6f);
        muestrear(c, t, t2, q2, s2);
        if (nodoCadera >= 0) {                 // sin desplazamiento horizontal propio del clip
            Vec3 d = t2[nodoCadera] - caderaRef;
            float dv = cp.sinVertical ? 0.0f : punto(d, arribaCadera);
            t2[nodoCadera] = caderaRef + arribaCadera * dv;   // solo sube o baja (agacharse, salto)
        }
        if (cp.mascara != TODO) {              // capa parcial: se mezcla sobre lo acumulado
            for (size_t i = 0; i < N; ++i) {
                if (cp.mascara != SOBRE && nodos[i].zona != cp.mascara) continue;
                T[i] = T[i] + (t2[i] - T[i]) * cp.peso;
                Q[i] = slerp(Q[i], q2[i], cp.peso);
                S[i] = S[i] + (s2[i] - S[i]) * cp.peso;
            }
            continue;
        }
        acumulado += cp.peso;
        float u = (acumulado <= cp.peso + 1e-6f) ? 1.0f : cp.peso / acumulado;
        for (size_t i = 0; i < N; ++i) {
            T[i] = T[i] + (t2[i] - T[i]) * u;
            Q[i] = slerp(Q[i], q2[i], u);
            S[i] = S[i] + (s2[i] - S[i]) * u;
        }
    }
    global.resize(N);
    for (size_t i = 0; i < N; ++i) {           // los padres siempre preceden a sus hijos
        Mat4 local = Mat4::trs(T[i], Q[i], S[i]);
        global[i] = nodos[i].padre >= 0 ? global[nodos[i].padre] * local : ajuste * local;
    }
}

// ---------------------------------------------------------------------
//  Skinning lineal: v' = Σ w_k · (G_k · B_k⁻¹) · v
// ---------------------------------------------------------------------
void ModeloAnimado::dibujar(Renderizador& r, const std::vector<Capa>& capas) const {
    if (!vbo || pos.empty()) return;
    std::vector<Mat4> global;
    calcularPose(capas, global);
    std::vector<Mat4> piel(huesos.size());
    for (size_t h = 0; h < huesos.size(); ++h) piel[h] = global[huesos[h].nodo] * huesos[h].inversaBind;

    const size_t NV = pos.size();
    float* o = salida.data();
    for (size_t v = 0; v < NV; ++v, o += 8) {
        Vec3 p, n;
        if (nodoRigido[v] >= 0) {
            p = global[nodoRigido[v]].punto(pos[v]);
            n = global[nodoRigido[v]].vector(nor[v]);
        } else {
            for (int k = 0; k < 4; ++k) {
                int h = idx4[v * 4 + k];
                if (h < 0) continue;
                float w = peso4[v * 4 + k];
                p += piel[h].punto(pos[v]) * w;
                n += piel[h].vector(nor[v]) * w;
            }
        }
        n = normalizar(n);
        o[0] = p.x; o[1] = p.y; o[2] = p.z; o[3] = n.x; o[4] = n.y; o[5] = n.z;
        o[6] = uv[v * 2]; o[7] = uv[v * 2 + 1];
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, salida.size() * sizeof(float), salida.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    const int stride = 8 * sizeof(float);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, stride, (void*)0);
    glNormalPointer(GL_FLOAT, stride, (void*)(3 * sizeof(float)));
    glTexCoordPointer(2, GL_FLOAT, stride, (void*)(6 * sizeof(float)));
    for (const Sub& s : subs) {
        glColor3f(s.color.x, s.color.y, s.color.z);
        r.textura(s.tex);
#ifdef __EMSCRIPTEN__
        glDrawElements(GL_TRIANGLES, s.cantidad, GL_UNSIGNED_SHORT, (void*)(s.primero * sizeof(unsigned short)));
#else
        glDrawElements(GL_TRIANGLES, s.cantidad, GL_UNSIGNED_INT, (void*)(s.primero * sizeof(unsigned)));
#endif
        r.contar(s.cantidad / 3);
    }
    r.textura(0);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
