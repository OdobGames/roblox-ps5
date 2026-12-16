# Roblox para PS5 (homebrew)

Ejecuta el cliente **Android** de Roblox en una PS5 con homebrew. El paquete contiene el motor.
Si falta el juego, al abrir la aplicación se intenta descargar desde APKPure.

*English below.*

## Instalación

1. Instala la app desde **Prospero Store** (o descomprime `PPSA26384.zip` en `/data/homebrew/` y
   regístrala con ShadowMountPlus).
2. Abre la app con conexión a Internet. Si ya tienes Roblox, se usará tu archivo. En una instalación
   nueva se descarga la versión arm64 **2.748.1527** desde APKPure (tercero, 142 020 600 bytes).
   Verás avisos de progreso. El motor comprueba el SHA-256 antes de utilizar el archivo.
3. Si falla la descarga, vuelve a abrir la app o copia tu APK o XAPK arm64 de Roblox a
   **`/data/hydroid/games/`** por PS5 Upload. También puedes copiarlo antes del primer arranque.

Pon el juego en `/data/hydroid/games/` y no dentro de la carpeta de la app: Prospero Store reemplaza esa
carpeta al actualizar la app y el archivo se perdería. Si hay varias versiones del archivo, se usa la
más nueva.

## Novedades en 01.004.000

- **Chat de voz funcional**: captura de micrófono de PS5 (DualSense o headset) mediante `libSceAudioIn.sprx`, entrada AAudio/OpenSL, `WebRtcAudioManager` y respuestas `PermissionsProtocol` para `MICROPHONE_ACCESS`.
- **Soporte de teclado y ratón USB/Bluetooth (Issue #6)**: detección en caliente mediante `libSceKeyboard.sprx` y `libSceMouse.sprx` (movimiento de cursor libre o cámara bloqueada FPS / Shift Lock, clic izquierdo/derecho/central, rueda, WASD, Espacio, Shift, Enter, Esc y atajos), conviviendo sin conflictos con el DualSense.
- **Estabilidad y rendimiento (Donas4Ceos, PR #5)**: base de datos en memoria `RamDb` con volcado atómico WAL en 2 fases (ping-pong), salida limpia desde el Quick Menu con `sceSystemServiceLoadExec`, limitador de spam de logs de Roblox, creación automática de `/data/hydroid/games` y omisión de la extracción previa de `.so` ARM64 cuando se usa el modo nativo x86-64.

## Novedades en 01.003.001

- **Arreglo de estabilidad del modo nativo**, de **Donas4Ceos** (PR #5): cada hilo tiene su propia pila de
  señales. Antes la compartían, y Roblox podía cerrarse sin aviso.

## Novedades en 01.003.000

- **Roblox corre de forma nativa en la PS5**: la app usa la librería x86-64 que Roblox publica para esta
  misma versión, en lugar de traducir la de ARM. En la PS5 de pruebas el primer fotograma pasó de 15 s a
  3,7 s, y una experiencia pesada abrió en 2,5 s. La primera vez descarga unos 55 MB con una pantalla de
  progreso y comprueba la firma de Roblox. Vale también para las versiones que vengan. Si la descarga
  falla, o si dos arranques nativos seguidos fallan (no llegan a dibujar, o se detecta un cierre por error
  en los primeros 10 minutos), usa el modo ARM64 de siempre durante 5 arranques y después lo intenta otra
  vez. `ForceArm64` en `data/tools.txt` fuerza el modo ARM64. El soporte nativo es de **Donas4Ceos** (PR #4).
- **La app repara sola la caché de Roblox al arrancar**: si se cerró con descargas a medias, quita las
  entradas sin archivo para que Roblox las vuelva a pedir. Si la base de datos está dañada, o la app se
  acaba de instalar sobre datos viejos, empieza con una caché limpia. La cuenta y los ajustes no se tocan.
- **Experiencias pesadas más rápidas de abrir**: la base de datos de la caché de Roblox vive en memoria y
  se guarda aparte, porque la PS5 frena cada escritura pequeña (idea del PR #4, con un guardado que
  resiste cierres). `NoRamDb` en `data/tools.txt` la desactiva.
- **Roblox se actualiza solo, pero solo cuando hace falta**: la app conserva la versión probada
  (2.748.1527). Solo si el servidor de Roblox la rechaza en el juego (aviso de versión no compatible),
  la app lo anota. Al abrirla de nuevo, una pantalla de carga muestra la descarga con su barra de
  progreso y después arranca Roblox. No hace falta reiniciar otra vez. Antes de descargar, la app
  consulta al servidor de Roblox si esa versión necesita actualizarse.
  Cada APK se comprueba con la firma de Roblox antes de usarse. Si algo falla, arranca la versión
  que ya tenías. La sesión y los ajustes se conservan. Los archivos vienen del repositorio
  `Roblox-DeployHistory-Updates/android-runner`, una copia de los archivos de Google Play.
- En el **Quick menu**, la opción *Roblox updates* tiene tres valores: *Auto* (lo anterior), *Off*
  (nunca actualiza) y, con X, *Next start* (actualiza en el próximo arranque).
- **Vibración del DualSense** cuando una experiencia usa la vibración de Roblox (`NoRbxHaptics` en
  `data/tools.txt` la desactiva).
- **Roblox usa el idioma de la PS5.**
- El mando se vuelve a conectar solo si deja de responder, y se anuncia de nuevo a Roblox tras un
  teletransporte o un cambio de servidor.
- La caché de pipelines de Vulkan se guarda entre arranques: las experiencias ya visitadas cargan sus
  shaders antes.
- El menú de Roblox recibe sus parámetros de inicio en el momento correcto (según el PR #4, antes podía
  quedarse a 1 fps).
- Correcciones de audio (un canal que no se cerraba) y de red (llamadas interrumpidas). Las lecturas de
  `/proc` se sirven desde memoria.
- Aportes de **Donas4Ceos** (PR #4), integrados por partes y revisados.
- **Conocido**: alguna ropa en capas puede verse mal en el avatar (ya pasaba en 01.002.000).

## Novedades en 01.002.000

- **Salir de una experiencia al menú ya no deja el mando sin respuesta**, y el menú vuelve antes: en
  las pruebas, el tiempo hasta que el menú se dibuja bajó de unos 21 s a entre 1 y 7 s. A veces
  todavía tarda bastante más; se sigue investigando.
- **Menos tirones al cargar**: los archivos de caché de Roblox se guardan también en memoria (hasta
  1 GiB) y las escrituras de caché ya no bloquean las lecturas. En el primer minuto de una experiencia,
  el peor grupo de 256 aperturas de archivo pasó de 6,6 s a 0,15 s.
- **Roblox reconoce la PS5**: ve su GPU y 16 GB de memoria en lugar de los de un móvil, así que usa sus
  niveles altos de memoria y texturas.
- **Ajustes de carga para la PS5** (FastFlags de Roblox): más descargas de recursos en paralelo, más
  presupuesto de texturas y mayor distancia de carga de modelos y terreno, para que aparezcan menos
  texturas en blanco. Escribe `NoRbxPerfFlags` en `data/tools.txt` para desactivarlos.
- **Descarga automática del juego, solo la primera vez**: si no encuentra Roblox, la app descarga la
  versión probada desde APKPure, comprueba su tamaño y su SHA-256 y la guarda en `/data/hydroid/games/`.
  En los siguientes arranques usa ese archivo, sin volver a descargarlo.
- Menos escrituras en disco mientras juegas: el registro y la lista de bloques de arranque se escriben
  por lotes.

## Tus datos

La sesión, los ajustes y la caché de Roblox se guardan en `/data/android-fast/games/`, fuera de la
carpeta de la app, y se conservan al actualizarla. Para empezar de cero, borra esa carpeta.

## Rendimiento y límites conocidos

- La primera vez que abres el juego tarda más: el código ARM se traduce para el procesador de la PS5, y
  esa traducción se guarda para los siguientes arranques.
- Los juegos ligeros van a 55-60 fps; los muy pesados pueden quedarse en 30.
- Dos sonidos de la interfaz de Roblox no se cargan.
- La caché de lectura de Roblox usa hasta 1 GiB adicional si hay al menos 4 GiB libres (384 MiB con
  3 GiB libres; con menos, se apaga).
  Escribe `NoRbxCache` en `data/tools.txt` dentro de la app para desactivarla al reiniciar.
  En `android.log`, las líneas `rbx-cache` indican memoria, aciertos y descartes.
- Si el servidor de Roblox deja de aceptar esta versión, la app descarga la nueva al abrirla otra vez
  (ver 01.003.000). La versión nueva no está probada en la PS5 de antemano.
- No es un cliente oficial. Usarlo puede ir contra las condiciones de uso de Roblox: tú decides si lo
  usas con tu cuenta.

## Cómo está hecho

La app es un motor que ejecuta juegos Android en la PS5 (Hydroid), configurado para Roblox. Código en
`src/`; compilación en [BUILD.md](BUILD.md); para armar el zip de la app, `tools/make_release.sh`.

Construido sobre [dynarmic](https://github.com/lioncash/dynarmic) (JIT de ARM) ·
[FalsoJNI](https://github.com/v-atamanenko/FalsoJNI) (JNI) ·
Mesa ([OpenGL](https://github.com/darkxex/ps5-opengl), [RADV Vulkan](https://github.com/mihawk-99/PS5_Vulkan)) ·
[ANGLE](https://chromium.googlesource.com/angle/angle) · [astc-encoder](https://github.com/ARM-software/astc-encoder) ·
[FFmpeg](https://ffmpeg.org) · [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) · [Boost](https://www.boost.org) ·
[stb](https://github.com/nothings/stb) · [Android NDK](https://developer.android.com/ndk) ·
el `libc.prx` generado de [ps5-native-app-boilerplate](https://github.com/blackbearreloaded/ps5-native-app-boilerplate) (GPL-3.0-or-later).
Fuentes: [Outfit](https://github.com/Outfitio/Outfit-Fonts) y [Noto Sans CJK](https://github.com/notofonts/noto-cjk) (SIL OFL) ·
íconos: [Hugeicons](https://hugeicons.com) (MIT) · certificados raíz de Mozilla, como los distribuye
[curl](https://curl.se/docs/caextract.html) (MPL-2.0).

Roblox es una marca de Roblox Corporation. Este proyecto no está afiliado a Roblox ni a Sony, y no
contiene archivos de Roblox ni de Sony.

Licencia: GPL-3.0 ([LICENSE](LICENSE)).

---

# Roblox for PS5 (homebrew)

Runs the **Android** Roblox client on a PS5 with homebrew. The engine package does not include Roblox.

1. Install the app from **Prospero Store** (or unzip `PPSA26384.zip` into `/data/homebrew/` and register
   it with ShadowMountPlus).
2. Start the app. If Roblox is missing, the loader downloads the tested **arm64 2.748.1527** XAPK
   from APKPure (third party) and verifies its size and SHA-256 before use.
3. For a manual install or update, copy an arm64 Roblox APK or XAPK to **`/data/hydroid/games/`**.
   Existing installs skip the download. A failed download can be retried on the next launch.

**New in 01.004.000**

- **Working voice chat**: PS5 microphone capture (DualSense or headset) via `libSceAudioIn.sprx`, AAudio/OpenSL input streams, `WebRtcAudioManager`, and `PermissionsProtocol` authorization for `MICROPHONE_ACCESS`.
- **USB & Bluetooth keyboard and mouse support (Issue #6)**: hot-plug input via `libSceKeyboard.sprx` and `libSceMouse.sprx` (cursor movement, FPS/Shift-Lock camera, left/right/middle click, scroll wheel, WASD, Space, Shift, Enter, Esc, and shortcuts), alongside the DualSense controller.
- **Stability and performance (Donas4Ceos, PR #5)**: 2-phase ping-pong atomic WAL-only `RamDb` flush, clean PS5 exit from the Quick Menu (`sceSystemServiceLoadExec`), Roblox log rate-limiter, automatic `/data/hydroid/games` creation, and skipping upfront ARM64 `.so` extraction in x86-64 native mode.

**New in 01.003.001**

- **Stability fix for native mode** by **Donas4Ceos** (PR #5): every thread has its own signal stack. They
  shared one before, and Roblox could close without warning.

**New in 01.003.000**

- **Roblox runs natively on the PS5**: the app uses the x86-64 library Roblox publishes for this same
  version instead of translating the ARM one. On the test PS5 the first frame went from 15 s to 3.7 s,
  and a heavy experience opened in 2.5 s. The first time it downloads about 55 MB, with a progress
  screen, and checks Roblox's signature. Later Roblox versions use it too. If the download fails, or two
  native starts in a row fail (nothing drawn, or an error exit detected in the first 10 minutes), it uses
  the ARM64 mode for 5 starts and then tries again. `ForceArm64` in `data/tools.txt` forces the ARM64
  mode. Native support is **Donas4Ceos**' work (PR #4).
- **The app repairs Roblox's cache by itself at start**: after a close with downloads half done, entries
  without their file are removed so Roblox asks for them again. A damaged database, or an install over
  older data, starts with a clean cache. The account and the settings are not touched.
- **Heavy experiences open sooner**: Roblox's cache database lives in memory and is saved aside, since
  the PS5 slows down every small write (PR #4's idea, with saves that survive a close). `NoRamDb` in
  `data/tools.txt` turns it off.
- **Roblox updates itself, only when it has to**: the app keeps the tested version (2.748.1527). Only
  when Roblox's server turns it away in game (an unsupported-version disconnect) does the app take
  note. On the next start a loading screen shows the download with a progress bar, then Roblox
  starts, with no second restart. Before downloading, the app asks Roblox's server whether that
  version needs an update. Each APK is checked against Roblox's signing certificate before use; if
  anything fails, the version you had starts. Your sign-in and settings stay. The files come from
  `Roblox-DeployHistory-Updates/android-runner`, a copy of Google Play's files.
- Quick menu *Roblox updates*: *Auto* (the above), *Off* (never), and Cross for *Next start*.
- DualSense vibration when an experience uses Roblox's haptics (`NoRbxHaptics` in `data/tools.txt`
  turns it off).
- Roblox uses the PS5's language.
- The controller reconnects by itself if it stops answering, and is announced to Roblox again after a
  teleport or a server change.
- Vulkan's pipeline cache is kept between starts: experiences visited before load their shaders sooner.
- Roblox's menu gets its start parameters at the right time (PR #4 reports it could stay at 1 fps).
- Fixes for audio (a channel never closed) and networking (interrupted calls); `/proc` reads are served
  from memory.
- Contributions by **Donas4Ceos** (PR #4), merged in parts after review.
- **Known**: some layered clothing can look wrong on the avatar (it already did in 01.002.000).

**New in 01.002.000**

- Leaving an experience no longer leaves the controller unresponsive, and the menu comes back sooner:
  in testing, the time until the menu draws went from about 21 s to 1-7 s. It can still take much
  longer at times; this is still being worked on.
- Fewer stutters while loading: Roblox's cache files are also kept in memory (up to 1 GiB), and cache
  writes no longer block reads. In the first minute of an experience, the worst group of 256 file opens
  went from 6.6 s to 0.15 s.
- Roblox sees the PS5's GPU and 16 GB of memory instead of a phone's, so it uses its high memory and
  texture tiers.
- PS5 loading settings (Roblox FastFlags): more asset downloads in parallel, a bigger texture budget and
  a longer model and terrain streaming distance, for fewer blank textures. Put `NoRbxPerfFlags` in
  `data/tools.txt` to turn them off.
- The game is downloaded only once: if Roblox is missing, the app downloads the tested version from
  APKPure, checks its size and SHA-256 and keeps it in `/data/hydroid/games/`. Later starts use that file.
- Fewer disk writes while playing: the log and the start-up block list are written in batches.

Keep the game file in `/data/hydroid/games/`, not in the app's folder: Prospero Store replaces that
folder when it updates the app. Your sign-in, settings and cache live in `/data/android-fast/games/` and
survive updates. First start is slower (ARM code is translated, then cached). Light games run at
55-60 fps, very heavy ones may stay at 30. This is not an official client; using it may break Roblox's
terms of use.

Roblox is a trademark of Roblox Corporation. This project is not affiliated with Roblox or Sony and
contains no Roblox or Sony files. License: GPL-3.0.
