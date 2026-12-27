# REVCHOP 1.0

Plugin de chopping y reverse (C++17, JUCE 8.0.4). VST3, Standalone y AU (solo macOS).

## Estado de las pruebas
| Plataforma | Estado |
|---|---|
| Linux x86_64, VST3 | Compilado; pluginval nivel 8 superado |
| Linux, Standalone | Compilada; arranca. Sin tarjeta de sonido: no se ha escuchado |
| Windows / macOS / AU | **No compilados ni probados** |
| DAW real, arrastrar al DAW | **No probado** |

## Compilar
Requisitos: CMake 3.22+, Git y un compilador C++17 (JUCE se descarga solo).
- Windows: Visual Studio 2022 con "Desarrollo para escritorio con C++".
- macOS: Xcode y sus herramientas de línea de comandos.
- Ubuntu: `sudo apt install build-essential cmake git pkg-config libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev`

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```
Resultados en `build/REVCHOP_artefacts/Release/` (carpetas `VST3`, `AU`, `Standalone`).

Pruebas: añade `-DREVCHOP_TESTS=ON`, compila y ejecuta `RevchopTests` (en `build/RevchopTests_artefacts/Release/`).

También hay un flujo de GitHub Actions (`.github/workflows/build.yml`, sin ejecutar todavía) que compila en Windows y macOS.

## Instalar
| Formato | Windows | macOS | Linux |
|---|---|---|---|
| VST3 | `C:\Program Files\Common Files\VST3` | `~/Library/Audio/Plug-Ins/VST3` | `~/.vst3` |
| AU | | `~/Library/Audio/Plug-Ins/Components` | |

Copia la carpeta completa `REVCHOP.vst3` (o `REVCHOP.component`) y vuelve a escanear en el DAW.
En macOS, para distribuirlo a terceros hay que firmarlo y notarizarlo.

## Uso
1. **New source** (o arrastra un archivo a la ventana): cargar audio (máx. 30 s), capturar la entrada durante un bucle, o usar el loop de demostración.
2. Pulsa play en el DAW. El bucle sigue BPM, posición y compás del host. El botón **Play** sirve sin transporte (BPM en FX).
3. Rejilla: cada columna es un paso. Clic arriba = adelante; clic abajo = invertido; clic sobre la celda activa = silenciar; arrastrar = reordenar; rueda o clic derecho = pitch del chop.

En la Standalone, JUCE silencia la entrada por defecto para evitar acoples; actívala en *Options* antes de capturar.

## Funciones
- 8 chops. Longitud del bucle: 1/4 a 4 compases, o **Transient** (cortes en ataques, bucle de 1 compás).
- Reverse: por chop (patrón libre), global, alternado, aleatorio.
- Pitch de -12 a +12 st sin cambiar la duración; global, o global + desplazamiento por chop.
- Fade 0,5 a 100 ms; Mix; Output -24 a +24 dB con limitador suave (techo 0 dBFS); Bypass.
- FX: stutter 1x a 8x, half-time y doble velocidad.
- **Generate** (orden, reverse y silencios aleatorios), deshacer/rehacer, 7 presets de fábrica, presets propios y favoritos.
- Exportación WAV 24 bits: patrón completo o chops sueltos (menú del engranaje, o los dos botones de la derecha). Arrastrarlos entrega archivos al DAW; un clic los guarda en `Música/REVCHOP Exports`.
- El proyecto del DAW guarda parámetros, patrón y el audio (FLAC).

## Decisiones sobre la referencia
- La imagen está en perspectiva; la interfaz es su vista frontal, escalable con proporción fija.
- **2x OS**: sobremuestrea el limitador de salida (no el pitch).
- **Los dos botones de Drag to export**: naranja = patrón completo; gris = chops sueltos.
- **FX**: la imagen solo muestra la pestaña; su contenido es una propuesta.
- **Añadidos**: botón Play y la indicación de chop en reproducción.
- La tipografía es la sans del sistema y el texto de ayuda está en español.

## Arquitectura (`Source/`)
`PluginProcessor` (audio, transporte), `PluginEditor`, `ChopEngine`, `ReverseEngine`, `PitchEngine`, `PatternEngine`, `PresetManager`, `WaveformDisplay`, `ExportManager`.
Reproducción y exportación comparten `ChopEngine::render`. El hilo de audio no reserva memoria; los cambios se aplican al empezar cada paso.

## Limitaciones conocidas
- El pitch granular es sencillo: puede sonar granulado con intervalos grandes.
- La detección de ataques es básica (por energía).
- La exportación no incluye Mix ni Output; con reverse aleatorio exporta el primer ciclo.
- Deshacer no recupera un audio sustituido.
- Si un host restaurara el estado desde otro hilo con la ventana abierta, el acceso al audio de la interfaz no está protegido.
- Latencia fija (la del filtro 2x), comunicada al DAW.
- Licencia: distribuir el plugin exige cumplir la licencia de JUCE (AGPLv3 o comercial).
