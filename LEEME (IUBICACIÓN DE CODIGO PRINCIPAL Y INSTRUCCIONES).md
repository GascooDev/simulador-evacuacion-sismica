# Simulador de Evacuación Sísmica 3D

**Simulación y Evaluación de la Evacuación de Personas en Entornos 3D con Física Realista ante Eventos Sísmicos**
Computación Gráfica Avanzada · Diego Enrique Gasco Ramirez · Escuela de Ingeniería Informática · UNT

Prototipo en C++17 / OpenGL que implementa el diseño del informe (sección 9): una edificación 3D de un piso con física de cuerpos rígidos, excitación sísmica, ocupantes virtuales con navegación, señalización y evaluación del desempeño del usuario.

---
El programa empieza en src/main.cpp. Lee las opciones de línea de comandos (--demo, --semilla, --pga, etc.), crea el Simulador y lo ejecuta. Es el Anexo A del informe.

El que dirige todo es src/Sesion.cpp (con src/Sesion.h). Ahí está el bucle principal con la física a 120 Hz y las fases: menú, reconocimiento, alerta, sismo, evacuación y resultados. Desde ahí se llama a los demás módulos:
## 1. Librerías usadas y para qué

| Librería | Enlace | Uso en el programa |
|---|---|---|
| **GLFW** | `-lglfw3` | Ventana, contexto OpenGL, teclado y ratón |
| **GLEW** | `-lglew32` | Funciones modernas: VBO, shaders GLSL (Phong por fragmento) |
| **freeglut** | `-lfreeglut` | Fuentes bitmap del HUD y fuentes vectoriales de los carteles 3D ("SALIDA", "ZONA SEGURA") |
| **GLU** | `-lglu32` | `gluPerspective`, `gluLookAt`, `gluOrtho2D`, cuádricas (personas y árboles) |
| **Assimp** | `-lassimp` | Carga de los modelos `.obj` del mobiliario (`assets/modelos`) y de los personajes articulados (`assets/personajes`) |
| **SDL2** | `-lSDL2main -lSDL2` | Audio procedural: retumbo, alarma tipo SASPe, impactos, vidrios |
| **OpenGL / GDI** | `-lopengl32 -lgdi32` | Sistema |
| *extra* | `-lmingw32 -lwinmm` | `mingw32` es obligatorio para `SDL2main` en MinGW; `winmm` lo pide freeglut |

## 2. Instalación y compilación en Windows (MSYS2)

1. Instala [MSYS2](https://www.msys2.org) y abre la consola **MSYS2 MINGW64**.
2. Instala el compilador y las librerías:
   ```bash
   pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-make \
     mingw-w64-x86_64-freeglut mingw-w64-x86_64-glew mingw-w64-x86_64-glfw \
     mingw-w64-x86_64-assimp mingw-w64-x86_64-SDL2
   ```
3. En la carpeta del proyecto compila con **una** de estas opciones:
   ```bash
   mingw32-make            # usa el Makefile
   ./compilar.bat          # o desde cmd:  compilar.bat
   ```
   Comando equivalente:
   ```
   g++ -std=c++17 -O2 -Isrc src/*.cpp -o SimuladorSismo.exe -lmingw32 -lfreeglut -lglew32 -lglfw3 -lassimp -lSDL2main -lSDL2 -lopengl32 -lglu32 -lgdi32 -lwinmm
   ```
4. Ejecuta `./SimuladorSismo.exe`. Para ejecutarlo fuera de MSYS2 (doble clic u otra PC): `./copiar_dlls.sh` copia las DLL necesarias junto al `.exe`.

**Code::Blocks / Dev-C++:** agrega todos los `src/*.cpp` al proyecto, activa `-std=c++17` y en *Linker settings → Other linker options* pega la lista de librerías del punto 3 **en ese orden**. El directorio de trabajo debe ser la carpeta del proyecto (para encontrar `assets/`).

*Linux:* `sudo apt install libglfw3-dev libglew-dev freeglut3-dev libassimp-dev libsdl2-dev` y luego `make`.

## 3. Uso

Fases del ejercicio (sección 8.1.3: protección durante el movimiento y evacuación posterior):

1. **Reconocimiento** (35–50 s, duración desconocida para el usuario): recorrer el edificio y mirar los carteles de **ZONA SEGURA** y **SALIDA**. El sistema registra cuáles reconoce (CU-03/04).
2. **Alerta sísmica** (4 s, sirena tipo SASPe): iniciar la respuesta.
3. **Sismo**: ir a la zona segura más cercana y **agacharse (C)**. Los estantes se balancean o vuelcan, caen planchas del falso techo, se rompen ventanas, oscilan y caen luminarias, se corta la energía y un colapso **bloquea el pasillo** (oeste u este según la semilla) (CU-05).
4. **Evacuación**: al terminar el movimiento fuerte, caminar al **punto de reunión** exterior evitando escombros y cambiando de ruta si hace falta (CU-06/10/11).
5. **Resultados**: puntaje, nivel de preparación, retroalimentación y métricas (CU-07/09).

| Tecla | Acción |
|---|---|
| W A S D / flechas · ratón | Caminar · mirar |
| Shift | Correr (se registra como conducta de riesgo) |
| C | Agacharse / levantarse |
| V · M · R | Tercera persona · minimapa · ruta sugerida (queda registrada como ayuda) |
| G | Iniciar el sismo ya (durante el reconocimiento) |
| P / ESC | Pausa (Q = abandonar, CU-08) |
| F3 · F5 · F12 | Panel de rendimiento · modo demostración (piloto automático) · captura BMP |

Opciones de línea de comandos (`--ayuda` las lista): `--semilla N` (escenario reproducible), `--pga 0.45`, `--acelerograma registro.csv`, `--ventana 1600x900`, `--pantalla-completa`, `--sin-sonido`, `--exploracion 20`, `--demo`, `--tercera-persona`, `--capturas 1.0`, `--test-colisiones`, `--galeria`.

### Personajes 3D
Los 10 ocupantes y el usuario son **personajes articulados distintos** (6 hombres y 6 mujeres), generados por `herramientas/generar_personajes.py` (`make personajes`) en `assets/personajes/`. Cada uno tiene su propia estatura, complexión, tono de piel, rostro, peinado, ropa y accesorios, y 12 partes unidas por articulaciones (cadera, rodilla, tobillo, hombro y codo). Así pueden **caminar, correr y agacharse cubriéndose la nuca**.

| Ocupante | Sala | Perfil |
|---|---|---|
| Lucía, estudiante (blusa lila, jean, mochila) | Aula 101 | prudente |
| Diego, estudiante (polo rojo, jean) | Aula 101 | impulsivo |
| María, docente (blazer azul, falda gris, lentes) | Aula 102 | prudente |
| Jorge, docente mayor (chompa, barba canosa) | Aula 102 | lento |
| Rosa, laboratorista (bata blanca) | Laboratorio | prudente |
| Kevin, estudiante (polera verde, gorra) | Laboratorio | impulsivo |
| Ana, bibliotecaria (vestido turquesa, cárdigan) | Biblioteca | prudente |
| Carmen, señora mayor (chompa granate, falda larga) | Biblioteca | lento |
| Luis, administrativo (camisa celeste, corbata) | Oficina | prudente |
| Pedro, vigilante (uniforme azul, gorra) | Hall | prudente |
| Brigadista (chaleco naranja), hombre o mujer según la semilla | — | usuario (tercera persona, tecla V) |

El estado de cada ocupante (normal, reacción, protección, evacuación…) se muestra con el color de su punto en el minimapa.

`SimuladorSismo --galeria` guarda vistas de todos los personajes en `resultados/galeria/`: de frente, de espalda, rostros y poses. `python herramientas/bmp_a_png.py resultados/galeria/*.bmp` las convierte a PNG. Si falta `assets/personajes/`, el simulador vuelve a las figuras simples.

**Acelerogramas reales:** formato CSV `t(s), ax(g), az(g)[, ay(g)]` (separador coma, punto y coma o tabulación). Con `--pga` se reescala a esa aceleración pico. Hay un archivo de **ejemplo de formato** (sintético) en `assets/acelerograma_ejemplo.csv`. Se pueden convertir registros peruanos (p. ej. de la red acelerográfica del CISMID-UNI o del IGP) a este formato.

## 4. Correspondencia con el informe

| Módulo (9.2) | Archivos | Contenido |
|---|---|---|
| 1. Gestión de sesión | `Sesion.*`, `main.cpp` | Fases, bucle con paso físico fijo de 120 Hz desacoplado del dibujo, pausa, menú |
| 2. Escenario y renderizado | `Escenario.*`, `Render.*`, `HUD.*` | Edificio (muros, columnas, losa), mobiliario Assimp, luminarias, ventanas, señalización, Phong, lotes estáticos (batching), descarte de luces, partículas |
| 3. Simulación física | `Fisica.*`, `Sismo.*` | Euler semi-implícito, barrido y poda, AABB, impulsos con restitución, fricción de Coulomb estática/cinética, CCD por subpasos, cuerpos dormidos, vuelco de Housner, oscilador forzado m·u''+c·u'+k·u = −m·a_g(t), acelerograma con envolvente y duración significativa de Arias |
| 4. Interacción | `Jugador.*` | Avatar, cámara 1.ª/3.ª persona, colisiones (CU-12/13/14) |
| 5. Navegación | `Navegacion.*`, `Personajes.*` | Grilla de ocupación, A*, replanificación ante bloqueos, campo de distancias, agentes con máquina de estados y repulsión social; personajes articulados con cinemática directa (marcha y postura de protección) |
| 6. Evaluación | `Evaluacion.*`, `PruebasColision.cpp` | Eventos con marca de tiempo, VD1, puntaje, retroalimentación, CSV, pruebas reproducibles |

### Datos que genera (carpeta `resultados/`)
- `sesiones.csv`: una fila por sesión (se acumula). Contiene: modo (usuario/demo), tiempo de reacción, tiempo hasta zona segura, % protegido, tiempo en riesgo, errores (salir durante el sismo, zonas de riesgo, correr, golpes), contactos, retrocesos, salida usada, tiempo de evacuación, zonas y salidas reconocidas, FPS mediana, p95 del fotograma, % de fotogramas > 33,3 ms, p95 de física, triángulos y draw calls máximos. Sirve para el pretest/postest y la HE5.
- `eventos_<fecha>.csv`: registro de eventos (CU-16).
- `rendimiento_<fecha>.csv`: tiempo por fotograma, física, triángulos y draw calls por cuadro.
- `pruebas_colision.csv`: salida de `--test-colisiones`.

### Validación del motor (`SimuladorSismo --test-colisiones`)
Resultados obtenidos al compilar este código:

| Prueba | Sensibilidad TP/(TP+FN) | Falsos positivos |
|---|---|---|
| Caída sobre losa de 5 cm, sin CCD | 74,0 % | 0 % |
| Caída sobre losa de 5 cm, **con CCD** | **100 %** | 0 % |
| Impacto contra muro de 20 cm, sin CCD | 80,5 % | 0 % |
| Impacto contra muro de 20 cm, **con CCD** | **100 %** | 0 % |
| Pares dinámicos (choque vs. holgura 1–50 mm) | 100 % | 0 % |

Umbrales teóricos (8.3.3): el bloque **no desliza** con a = 0,80 y 0,95·μg y **sí desliza** con 1,05 y 1,20·μg. Con 1,05·μg se desplaza 0,394 m en 2 s; el valor analítico es ½·(0,05·μg)·t² = 0,392 m. El bloque con B/H = 0,25 es estable con a/g = 0,80 y 0,96·B/H, y se balancea y vuelca con 1,04 y 1,40·B/H.

## 5. Simplificaciones conocidas (para declararlas en el informe)
- Los cuerpos son cajas alineadas a los ejes (AABB). La rotación solo se modela en el **vuelco** de objetos esbeltos (bloque de Housner, un eje a la vez). No hay rotación libre en 3D.
- Las personas colisionan como cilindros. Su animación es cinemática (no física): partes rígidas sin deformación de malla (*skinning*), así que en las articulaciones puede verse alguna unión.
- La navegación usa una **grilla de ocupación** de 0,25 m (equivalente discreto de una NavMesh) con **A\*** y replanificación completa cuando un obstáculo invalida la ruta, en lugar de D* Lite incremental.
- El acelerograma por defecto es **sintético**: suma de armónicos con envolvente, escalado a la PGA pedida. Para mayor realismo usar `--acelerograma` con un registro real.
- No hay sombras proyectadas. La luz solar se atenúa bajo techo con un factor fijo.
- Algunos eventos son guionados para el entrenamiento: el colapso del pasillo ocurre en cada sesión y una plancha cae sobre quien no está en zona segura a los 7 s. Las caídas de escombros nunca ocurren sobre zonas seguras.
- El vuelco no crece de forma monótona con la PGA (un registro de 0,35 g puede volcar estantes y uno de 0,45 g no). Es un comportamiento conocido de los bloques en balanceo.
