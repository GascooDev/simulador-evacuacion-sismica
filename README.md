# Simulador de Evacuación Sísmica 3D

[![Compilar](../../actions/workflows/compilar.yml/badge.svg)](../../actions/workflows/compilar.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue) ![OpenGL](https://img.shields.io/badge/OpenGL-2.1%2B%20%2F%20GLSL%201.20-green) ![Licencia](https://img.shields.io/badge/licencia-MIT-lightgrey)

Simulador de entrenamiento en C++17 / OpenGL: el usuario, un estudiante, está en un salón de clases cuando suena la **alerta sísmica**, debe **protegerse en una zona segura** mientras el edificio tiembla, caen escombros y se rompen las ventanas, y luego **evacuar hasta el punto de reunión en el parque** esquivando derrumbes, un cable eléctrico caído y una réplica. Al final recibe un puntaje con retroalimentación y las métricas quedan en CSV.

Proyecto de Diego Enrique Gasco Ramirez, desarrollado para el curso de Computación Gráfica Avanzada (Escuela de Ingeniería Informática, UNT).

### ▶ [Jugar en el navegador](https://gascoodev.github.io/simulador-evacuacion-sismica/)

Gratis y sin instalar nada (WebAssembly + WebGL). En computador se juega con teclado y ratón; en celular o tableta aparecen controles táctiles (en horizontal).

| Protección en zona segura | Viga caída en la salida libre (hay que saltarla) |
|---|---|
| ![](docs/capturas/proteccion_zona_segura.png) | ![](docs/capturas/viga_puerta_b.png) |
| **Evacuación por el parque** | **Resultados y retroalimentación** |
| ![](docs/capturas/evacuacion_parque.png) | ![](docs/capturas/resultados.png) |
| **Protagonista y estudiante** | **«Agáchate, cúbrete y sujétate»** |
| ![](docs/capturas/personajes_estudiantes.png) | ![](docs/capturas/personajes_agachados.png) |

## ¿Por qué importa?

**El problema.** El Perú está en el Cinturón de Fuego del Pacífico: la placa de Nazca se hunde bajo la Sudamericana y produce sismos fuertes con frecuencia (Áncash 1970, Pisco 2007). Ante un sismo, la diferencia la hacen los primeros segundos: reconocer la alerta, protegerse en el lugar correcto y después evacuar sin correr, por una salida libre y lejos de fachadas, postes y cables. Esa respuesta se aprende con práctica, pero en los colegios y universidades:

- **Se practica poco y de forma predecible.** Los simulacros se hacen pocas veces al año, con fecha y hora anunciadas, la misma ruta y sin obstáculos. En la vida real la puerta de siempre puede estar bloqueada, puede caer un poste o venir una réplica.
- **No se mide a cada persona.** En un simulacro con cientos de estudiantes nadie registra cuánto tardó cada uno en reaccionar, si se protegió en una zona segura o junto a una ventana, si corrió o si pasó bajo un poste. Sin esa medición no hay retroalimentación individual.
- **Las situaciones peligrosas no se pueden ensayar.** No se puede derrumbar un techo, romper vidrios o tumbar un poste para entrenar; justamente son los momentos en que más se cometen errores.

**Lo que aporta este simulador.**

- **Práctica sin riesgo y repetible**, tantas veces como se quiera, desde el navegador y sin costo.
- **Escenarios que cambian en cada partida** (salida bloqueada, escombros, vidrios, postes que caen, réplica, corte de luz), para entrenar decisiones y no memorizar una ruta. Con `--semilla` el mismo escenario se repite para comparar intentos.
- **Medición objetiva**: tiempo de reacción a la alerta, llegada a una zona segura, conductas de riesgo (correr, salir mientras tiembla, pasar cerca de peligros), salida elegida y tiempo hasta el punto de reunión. Al final hay puntaje, estrellas y consejos concretos, y todo queda en CSV para que un docente o brigadista analice al grupo.
- **El protocolo correcto, reforzado**: alerta tipo SASPe, «agáchate, cúbrete y sujétate», evacuar caminando y un punto de reunión elegido con criterios de distancia a árboles, postes y edificios (explicados más abajo).

No reemplaza los simulacros oficiales de INDECI: los **complementa**, para que cada estudiante llegue al simulacro real (y a un sismo real) habiendo practicado y sabiendo qué hacer.

## Características

- **Física de cuerpos rígidos propia**: integración semi-implícita a 120 Hz desacoplada del dibujo, barrido y poda, impulsos con restitución, fricción de Coulomb estática y cinética, detección continua (CCD) por subpasos, cuerpos dormidos y **vuelco de Housner** para estantes y muebles esbeltos.
- **Sismo**: el suelo se mueve según un acelerograma sintético (armónicos con envolvente, duración significativa de Arias) o uno real en CSV; las luminarias son osciladores forzados `m·u'' + c·u' + k·u = −m·a_g(t)`; réplica más corta durante la evacuación.
- **Personajes con esqueleto, sin repetir**: el protagonista (esqueleto y animaciones de Mixamo), Mateo (estudiante, que te sigue mientras sales del salón), Jake (el docente: saluda a la clase, **decide por qué puerta evacuar** —evalúa la ruta por cada salida, descarta la bloqueada y lo anuncia— y cambia de ruta si un derrumbe la corta) Rover, el perro de la escuela, opcional (es un modelo de terceros que no se distribuye: si está en `assets/personajes3d/perro.glb` espera en el punto de reunión, se esconde mientras tiembla y festeja cuando llegas), y Max, un pastor alemán que pasea por la plaza, huye corriendo a campo abierto con la alerta, te espera afuera de la puerta libre y va contigo hasta el punto de reunión (clips de caminar, correr, reposo y juego); los rigs generados tienen 19 huesos, *skinning* lineal en CPU y mezcla de clips por zonas del cuerpo (piernas de la sentadilla + brazos sobre la nuca = «agáchate, cúbrete y sujétate»), salto y tropiezo.
- **Ocupantes autónomos**: grilla de navegación con A* (los montones de hasta 0,65 m se trepan; carpetas y bloqueos se rodean), reintento si no hay ruta o quedan quietos, replanificación cuando un derrumbe bloquea la ruta, campo de distancias al punto de reunión, repulsión social (Helbing) y perfiles de conducta (prudente, lento, impulsivo).
- **Render**: Phong por fragmento con 16 luces, **sombras del sol** (mapa de profundidad 2048² con PCF), modelos GLB/glTF con texturas embebidas, mipmaps y filtrado anisótropo, patrones procedurales, polvo en suspensión y partículas (polvo, vidrios, chispas).
- **Audio procedural estéreo** (SDL2, sin archivos): retumbo, sirena tipo SASPe, sirena lejana de emergencia, impactos, vidrios, crujidos de la estructura, derrumbes, chispas, alarmas de auto, pasos con sonido propio según el suelo (baldosa, césped, tierra, arena, madera del puente, concreto, vidrios rotos y escombros; más fuertes al correr), ladridos de los perros (dos formantes y tono que sube y cae; Max grave, Rover agudo, que gime escondido durante el sismo), el silbato del docente al indicar la salida, latido con poca salud, ambiente (viento y pájaros en el parque, que callan con el sismo; zumbido de los fluorescentes en el salón) y sonidos de interfaz (avisos según su gravedad, estrellas y fanfarria final); panorámica 3D, atenuación por distancia y oclusión, y reverberación de Schroeder según el ambiente.
- **Tres niveles de dificultad** que cambian la cantidad de escombros, los que caen cerca del usuario (con aviso de polvo), los montones que hay que **saltar**, una viga caída en la salida libre que hay que **saltar**, el cable con chispas, la réplica, la pérdida de equilibrio, el daño y el tiempo límite.
- **Evaluación**: eventos con marca de tiempo, tiempo de reacción, tiempo protegido, zonas de riesgo, golpes, salud, tropiezos, desempeño en la réplica, puntaje (0–100), retroalimentación y rendimiento técnico (FPS, p95 del fotograma, triángulos, draw calls).

## El salón

Salón de clases con **techo a dos aguas de tejas** (aleros de 0,7 m, hastiales y cumbrera) y dos **puertas de salida dobles que abren hacia afuera**, como exige la norma para locales de reunión; durante el sismo las hojas oscilan sobre sus bisagras. Con el movimiento fuerte se desprenden **tejas del alero**: caen junto a los muros y pueden golpear a quien esté bajo el alero, por eso pegarse a la fachada al salir cuenta como zona de peligro.

## ¿Por qué el punto de reunión está donde está?

Afuera del salón hay estructuras que pueden hacer daño durante el sismo y la réplica, y cada una tiene un **radio de peligro**:

| Peligro | Radio | Qué pasa |
|---|---|---|
| Poste de luz (6 m) | altura + 0,5 m | Los postes dañados pueden ceder **en cualquier momento**, desde el sismo hasta el final de la evacuación (más con temblor y si pasas debajo). Antes crujen, chispean y se tambalean 1,4 s ("¡Un poste se va a caer!"); suelen caer hacia quien está debajo (barra rígida que pivota en su base: θ'' = 3g/2L·sen θ) y golpean al usuario (−35 de salud), a los ocupantes (los derriban) y al perro. Si en la caída tocan la escuela, un árbol o un auto quedan recostados en ellos (sin atravesarlos; del techo caen tejas, el auto activa su alarma) |
| Árbol | copa + margen (2,8 m y 3,8 m) | Caen ramas dentro de la copa |
| Fachada del salón | altura + 1,75 m | Caen tejas del alero y otros elementos junto a los muros |
| Cable caído | 2,5 m | Descarga eléctrica |

El punto de reunión **no es un lugar fijo elegido a ojo**: al construir el escenario se buscan en el parque todos los rectángulos transitables de 5 × 4 m (sin agua, bancas ni desniveles), y se elige el que tiene más holgura respecto del peligro más cercano. Después se instalan los postes, **ninguno a menos de su altura + 2 m del punto de reunión**. El juego explica la elección al llegar (por ejemplo: *«el árbol más cercano está a 3 m —sus ramas alcanzan 2,8 m—, el poste más cercano a 10 m —mide 6 m— y el salón a 30 m»*). El minimapa dibuja los radios de peligro en rojo, las rutas de los ocupantes y del piloto automático los evitan (A* con costo extra) y la evaluación registra el tiempo que pasaste dentro de ellos; durante la réplica solo cuenta como protegido estar en el punto de reunión o agachado fuera de todo radio.

## Controles

| Tecla | Acción |
|---|---|
| W A S D / flechas · ratón | Caminar · mirar |
| Espacio | Saltar (escombros bajos) |
| C | Agacharse / levantarse (cubrirse; agachado no te puedes desplazar, solo mirar alrededor) |
| Shift | Correr (se registra como conducta de riesgo) |
| D · ← → | Dificultad en el menú |
| TAB | En los resultados: ver las estadísticas completas y el rendimiento |
| V · M · R | Cámara en 1.ª / 2.ª (de frente) / 3.ª persona (empieza en 3.ª) · minimapa · ruta sugerida (se registra como ayuda) |
| G | Iniciar el sismo ya (durante el reconocimiento) |
| P / ESC | Pausa (Q = abandonar) |
| F3 · F5 · F12 | Panel de rendimiento · piloto automático · captura PNG |
| En el menú: D · + / − | Dificultad · aceleración pico del suelo (PGA) |

**En celular o tableta** (versión web): palanca izquierda para caminar, arrastrar a la derecha para mirar y botones para agacharse, saltar, correr, pausar, ver el mapa, cambiar la cámara, pedir la ruta e iniciar el sismo. El juego se pausa si el celular queda en vertical.

### Fases

1. **Reconocimiento** (35–50 s, duración desconocida): recorrer el salón y mirar los carteles de **ZONA SEGURA** y **SALIDA**. Las dos puertas están **cerradas**: nadie sale del salón hasta que empieza el sismo, cuando se abren.
2. **Alerta sísmica** (4 s): iniciar la respuesta.
3. **Sismo**: ir a la zona segura más cercana y agacharse. Los estantes se balancean o vuelcan, caen planchas del falso techo y escombros, oscilan y caen luminarias, se rompen ventanas, se corta la energía y un **derrumbe bloquea una de las dos puertas**.
4. **Evacuación**: caminar hasta el **punto de reunión del parque**; en los niveles altos hay montones que saltar, una viga caída frente a la otra puerta, tejas que caen del alero junto a los muros, un poste de alumbrado caído con el cable energizado y una **réplica**.
5. **Resultados**: puntaje, nivel de preparación, retroalimentación y métricas.

### Niveles de dificultad

| | Básico | Intermedio | Avanzado |
|---|---|---|---|
| Escombros del techo | ×0,8 | ×1,8 | ×2,8 |
| Escombros cerca del usuario (con aviso) | no | cada ~4,5 s | cada ~2,6 s |
| Montones de escombros (saltar) | 0 | 3 | 6 |
| Viga en la salida libre (agacharse) | no | no | sí |
| Cable eléctrico caído | no | sí | sí |
| Réplica (fracción de la PGA) | no | 45 % | 60 % |
| Pérdida de equilibrio / daño | baja | media | alta |
| Tiempo para evacuar | 300 s | 180 s | 120 s |

## Compilación

Dependencias: **GLFW**, **GLEW**, **freeglut**, **GLU**, **Assimp** y **SDL2** (además de las cabeceras de [stb](https://github.com/nothings/stb), incluidas en `src/externo/`).

### Windows (MSYS2 UCRT64)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,make,freeglut,glew,glfw,assimp,SDL2}
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build -j
./build/SimuladorSismo.exe
```

También funcionan `mingw32-make` (Makefile) y `compilar.bat`. Para llevar el `.exe` a otra PC, `./copiar_dlls.sh` copia las DLL necesarias; la integración continua publica además un `.zip` listo para ejecutar (pestaña *Actions*).

### Linux

```bash
sudo apt install cmake g++ libglew-dev libglfw3-dev freeglut3-dev libassimp-dev libsdl2-dev
cmake -S . -B build && cmake --build build -j
./build/SimuladorSismo
```

Ejecutar desde la carpeta del proyecto (o con `assets/` junto al ejecutable).

### Versión web (navegador)

El mismo código compila a WebAssembly con [Emscripten](https://emscripten.org) y se juega en el navegador (WebGL 1, sin instalar nada). En la web no hay Assimp: los modelos se **hornean** antes en una caché binaria propia, con las texturas ya reducidas.

```bash
pacman -S mingw-w64-ucrt-x86_64-emscripten     # una vez, en MSYS2 UCRT64
py -3 herramientas/preparar_web.py             # hornea modelos y copia los datos a build_web/datos
sh herramientas/compilar_web.sh                # genera build_web/salida/ (index.html, .js, .wasm, .data)
py -3 -m http.server 8765 --directory build_web/salida   # probar en http://localhost:8765
```

El contenido de `build_web/salida/` se publica tal cual (por ejemplo en GitHub Pages). Diferencias con escritorio: sin sombras proyectadas (WebGL 1 no tiene texturas de profundidad comparables), el perro Rover no se incluye, y el navegador solo captura el ratón tras un clic (Esc lo suelta y pausa la partida).

### Opciones de línea de comandos

`--dificultad basico|intermedio|avanzado`, `--semilla N` (escenario reproducible), `--pga 0.45`, `--acelerograma registro.csv`, `--ventana 1600x900`, `--pantalla-completa`, `--sin-sonido`, `--exploracion 20`, `--demo`, `--primera-persona` / `--segunda-persona` / `--tercera-persona`, `--capturas 1.0`, `--salir-al-terminar`, `--test-colisiones`, `--test-muros`, `--galeria` (ver `--ayuda`).

## Arquitectura

| Módulo | Archivos | Contenido |
|---|---|---|
| Sesión | `Sesion.*`, `main.cpp` | Fases, bucle con física de paso fijo, menú, HUD, sonido 3D, piloto automático |
| Escenario | `Escenario.*`, `Dificultad.h` | Salón, mobiliario físico, zonas seguras, salidas, peligros, parque (mapa de alturas y obstáculos) |
| Render | `Render.*`, `HUD.*` | Shaders GLSL, VBO, carga GLB/OBJ con Assimp, texturas, sombras, lotes estáticos |
| Personajes | `Animacion.*`, `Personajes.*` | Esqueletos, clips, mezcla por capas y *skinning* |
| Física | `Fisica.*`, `Sismo.*` | Cuerpos rígidos, colisiones, vuelco, movimiento del suelo |
| Interacción | `Jugador.*` | Cámara 1.ª/3.ª persona, salto, apoyo sobre escombros, equilibrio, salud |
| Navegación | `Navegacion.*` | Grilla, A*, campo de distancias, agentes |
| Evaluación | `Evaluacion.*`, `PruebasColision.cpp` | Métricas, puntaje, CSV, pruebas reproducibles del motor |
| Audio | `Audio.*` | Síntesis estéreo en el callback de SDL2 |

### Recursos 3D y herramientas

Los modelos se preparan con scripts de **Blender** (sin interfaz) en `herramientas/blender/`, de modo que el proceso es reproducible:

| Script | Qué hace |
|---|---|
| `exportar_parque.py` | Convierte los materiales a PBR, proyecta UV, deja el césped en `y = 0` y genera `parque_suelo.txt` (mapa de alturas, agua y cajas de colisión); con `--sin-arboles` exporta el parque sin sus árboles (42 k triángulos) y conserva sus troncos, donde el simulador coloca pinos |
| `exportar_aula.py` | Separa el mobiliario del *classroom* en piezas físicas (agrupa las partes que se tocan, reconoce los tipos repetidos) a escala real y escribe `aula_muebles.txt` |
| `exportar_objeto.py` | Escala, centra, reduce y comprime props (silla, estante, árboles); `--alfa` conserva la transparencia de las hojas y `--tarjetas` aligera un follaje de tarjetas sueltas (el pino: de 75 k a 9 k triángulos) |
| `reducir_glb.py` | Reduce las texturas de un GLB animado (el perro) sin tocar su esqueleto ni sus animaciones; `--quitar` elimina mallas sobrantes (la maleta de Rover) |
| `rig_personaje.py` | Detecta orientación y pose de brazos, crea un esqueleto de 19 huesos, calcula pesos de piel por distancia a los huesos con suavizado, anima 8 clips (incluido el saludo) y exporta variantes (`herramientas/personajes/*.txt`). Con `--materiales` conserva las texturas originales, `--texturas` vuelve a enlazar por nombre las imágenes que un FBX no encuentra, `--pesos-originales` reutiliza los pesos de un modelo ya riggeado, `--ocultos` borra el cuerpo tapado por la ropa, `--capucha` hace que una prenda siga al pecho y no a la cabeza, y `--zonas` asigna colores a materiales sin nombre reconocible |
| `preparar_animal.py` | Une un animal riggeado (FBX) con sus animaciones (un FBX por clip: reposo, caminar, correr, jugar) y su textura en un GLB (el pastor alemán) |
| `preparar_mixamo.py` | Une en un GLB el personaje de Mixamo y sus animaciones (reposo, caminar, correr), le asigna la textura, reduce la malla conservando los pesos y crea sobre su esqueleto los clips del simulacro (agacharse, cubrirse, saltar, caer) en una base de ejes deducida de los huesos |
| `inspeccionar.py`, `vista_interior.py`, `vista_poses.py` | Vistas previas para revisar cada paso |

`herramientas/reducir_texturas.py` reduce las texturas a 1024 px antes de incrustarlas.

### Datos que genera (`resultados/`)

- `sesiones.csv`: una fila por sesión con modo, dificultad, semilla, puntaje, tiempos de reacción y de llegada a la zona segura, % protegido, errores, golpes, salud final, tropiezos, saltos, desempeño en la réplica, FPS y rendimiento.
- `eventos_<fecha>.csv` y `rendimiento_<fecha>.csv`: eventos con marca de tiempo y tiempos por fotograma.

Para no acumular archivos, el juego conserva el detalle (eventos y rendimiento) de las **5 últimas partidas** y las **30 últimas filas** de `sesiones.csv`; lo más antiguo se borra al guardar una partida nueva.
- `pruebas_colision.csv`: salida de `--test-colisiones`.

## Validación y rendimiento

`SimuladorSismo --test-colisiones` (también en la CI):

| Prueba | Sensibilidad | Falsos positivos |
|---|---|---|
| Caída sobre losa de 5 cm, sin / **con CCD** | 74,0 % / **100 %** | 0 % |
| Impacto contra muro de 20 cm, sin / **con CCD** | 80,5 % / **100 %** | 0 % |
| Pares dinámicos (choque vs. holgura 1–50 mm) | 100 % | 0 % |

Umbrales: el bloque no desliza con a = 0,80 y 0,95·μg y sí con 1,05 y 1,20·μg; con 1,05·μg recorre 2,364 m en 2 s, frente al valor analítico ½·(1,05 − 0,75)·μg·t² = 2,354 m (μk = 0,75·μs). El bloque con B/H = 0,25 es estable con a/g = 0,80 y 0,96·B/H y vuelca con 1,04 y 1,40·B/H.

`SimuladorSismo --test-muros` (también en la CI) lanza a una persona corriendo en 72 direcciones desde una grilla de puntos del salón, con fotogramas de 0,1 s (el peor caso) y con cada una de las dos puertas bloqueada: **28 800 recorridos y 0 cruces indebidos**. Solo se sale por el vano de la puerta abierta, nunca a través de muros, ventanas, hojas de puerta ni el bloqueo. Sin los subpasos de movimiento ni las hojas sólidas, la misma prueba detecta 13 189 cruces.

La misma prueba revisa además:
- **El cuerpo completo**: 7 680 posturas de pie y agachado (cubriéndose, con la cabeza adelantada) pegadas a muros y ventanas, en 16 orientaciones, sin cabeza ni hombros dentro de un sólido. Cada persona tiene, además del tronco, cabeza y hombros que se ajustan juntos; al cubrirse, los ocupantes se orientan hacia el espacio libre.
- **El puente del parque**: una persona lo cruza de orilla a orilla en ambos sentidos (antes, dos filas del tablero quedaban marcadas como agua porque el trazado de rayos pasaba entre las tablas; `exportar_parque.py` ahora rellena esos huecos).
- **Los postes**: cada poste cae en 36 direcciones (540 caídas) y en ningún paso atraviesa muros, techo, troncos ni autos; 103 quedan recostados en una estructura, 40 de ellos contra la escuela. Sin el choque, 80 caídas atraviesan algo.

Rendimiento medido en una sesión de demostración a 1600×900 en nivel avanzado (GeForce GTX 1650, sombras activadas): **FPS mediana 102**, fotograma p95 14,2 ms, 0,8 % de fotogramas por encima de 33,3 ms, física p95 0,02 ms, hasta 579 k triángulos y 567 draw calls por fotograma.

## Simplificaciones conocidas

- Los cuerpos son cajas alineadas a los ejes (AABB); la rotación solo se modela en el vuelco (un eje a la vez).
- Las personas colisionan como cilindros; su animación es cinemática (clips mezclados), no física.
- La navegación usa una grilla de 0,25 m con A* y replanificación completa en lugar de una NavMesh con D* Lite.
- El acelerograma por defecto es sintético; para mayor realismo usar `--acelerograma` con un registro real (p. ej. de la red del CISMID-UNI o del IGP; hay un archivo de **formato de ejemplo** en `assets/acelerograma_ejemplo.csv`).
- Algunos eventos son guionados para el entrenamiento: el derrumbe en una puerta y una plancha sobre quien no está protegido a los 7 s; los escombros nunca caen sobre zonas seguras.
- Las sombras se calculan solo para el sol; las luminarias interiores no proyectan sombra.

## Proyecto abierto a mejoras

El simulador sigue creciendo y está **abierto a mejoras y a nuevos personajes**. Algunas ideas:

- **Más personajes**: más estudiantes, docentes y brigadistas con su propio comportamiento (personas con movilidad reducida que necesitan ayuda, alguien que entra en pánico, un brigadista que guía la evacuación). Basta con un modelo GLB con esqueleto y una línea en `assets/personajes3d/personajes3d.txt`.
- **Más escenarios**: otros pisos con escaleras, un laboratorio, la biblioteca o un colegio completo; otros tipos de emergencia (tsunami después del sismo, incendio).
- **Modo multijugador o de aula**, para que un grupo practique a la vez y el docente compare resultados.
- **Controles táctiles** para jugar en el celular o la tablet.
- Sombras proyectadas también en la versión web (WebGL 2).

Si quieres proponer una mejora, reportar un error o aportar un personaje, abre un *issue* o un *pull request* en este repositorio.

## Créditos

- Autor: **Diego Enrique Gasco Ramirez**.
- Protagonista: *Stylized Cartoon Boy 3D Character Rigged with Animations* de **AmeerHamza3d** (esqueleto y animaciones de Mixamo).
- Estudiante: *Cartoon Young Boy Rigged* de **giyas3dartist** (FBX con sus pesos de piel originales, agrupados por `rig_personaje.py --pesos-originales`).
- Tipografía del HUD: *Aileron* de Sora Sagano (dotcolon.net), licencia CC0; atlas generado con `herramientas/generar_fuente.py` (tildes, ñ y ¡ ¿ compuestas).
- Pastor alemán: *RSG Dogs Pack — German Shepherd* (malla, texturas y animaciones del paquete).
- Jake y el auto sedán: modelos de terceros aportados por el autor (ver su licencia de origen).
- Rover: personaje de terceros que **no se incluye** en este repositorio ni en la versión web; el simulador funciona igual sin él.
- Otros modelos 3D de terceros (salón *classroom*, parque *Park*, árboles *Tree with Falling Leaves* y *Evergreen Tree*, silla *classroom chair*, estante): conservan la licencia de su fuente original. Los esqueletos, animaciones, variantes de color y adaptaciones se hicieron con los scripts de `herramientas/blender/`.
- [stb_image / stb_image_write](https://github.com/nothings/stb) (dominio público / MIT).

El código se distribuye bajo la licencia MIT (ver [LICENSE](LICENSE)). El simulador complementa, y no reemplaza, los simulacros reales de INDECI.
