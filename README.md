# XAZA Mastering Engine MX-2026

Colección de plugins de mastering (VST3 / AU / Standalone) en C++ con JUCE 9. Diseño industrial mate,
pantalla CRT de fósforo verde y XAZA VISUAL ENGINE (visuales generativos reactivos al audio real).

| Plugin | Estado |
|---|---|
| XAZA LIMIT | true-peak (4x), look-ahead 1.5 ms, clipper suave, release automático, enlace estéreo, delta, unity gain + motor visual |
| XAZA SCOPE | LUFS M/S/I, LRA, true peak, objetivos de plataforma + motor visual |
| EQ, COMP, CLIP, SAT, STEREO, MULTIBAND, MASTER | pendientes (usarán el mismo sistema de diseño) |

## Motor visual

- 12 modos artísticos procedurales y 10 modos de medición exactos (espectro, osciloscopio, vectorscopio,
  espectrograma, forma de onda, LUFS, true peak, reducción de ganancia, correlación, entrada/salida).
- 13 controles, RANDOM, AUTO MORPH (cambia de geometría cada 16 tiempos), FULL (pantalla completa, Esc para salir), VISUAL on/off.
- Audio → UI sin locks: `AudioTap` (buffer circular preasignado) ; el análisis y el render corren en el hilo de la UI,
  sincronizados con la pantalla. Cero latencia añadida; con el editor cerrado o VISUAL apagado el hilo de audio no copia nada.
- Render por CPU con calidad adaptativa (~6 ms/frame a 640×360). Backend OpenGL: pendiente.

## Compilar

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # descarga JUCE 9.0.7
cmake --build build --config Release
```

Herramientas de verificación (en `build/tests`): `XalzaCoreTests` (33 tests de DSP y análisis),
`XalzaVisualPreview` (todos los modos en una imagen + tiempos), `XazaLimitSnapshot` / `XazaScopeSnapshot`
(capturas de los editores reales con audio pasando por el procesador), `XalzaUiPreview`.

## Estructura

- `modules/xalza_core/dsp` — limitador, clipper, crossover LR4, M/S, LUFS, true peak
- `modules/xalza_core/visual` — AudioTap, SignalAnalyzer, PhosphorScreen (CRT), VisualEngine
- `modules/xalza_core/ui` — LookAndFeel industrial, VisualDeck, LevelBar
- `plugins/*` — un directorio por plugin ; `assets/` — imágenes opcionales (ver assets/README.md)

Versión anterior (aluminio/naranja): `git checkout v0.1-aluminium`.
macOS: las builds no están firmadas todavía (`xattr -dr com.apple.quarantine`).

## The plugins

| Plugin | What it does |
|---|---|
| XAZA LIMIT | True-peak look-ahead limiter + clipper (4x) |
| XAZA SCOPE | LUFS / LRA / true-peak metering |
| XAZA EQ | 5-band EQ, HPF/LPF, Stereo/Mid/Side, interactive curve on the CRT |
| XAZA COMP | Bus compressor: soft knee, sidechain HPF, parallel mix |
| XAZA CLIP | 4x oversampled clipper, softness, delta |
| XAZA SAT | 4x saturation: tape/tube/transistor/fold, tone tilt, auto gain |
| XAZA STEREO | 3-band M/S width, mono bass, balance |
| XAZA MULTIBAND | 4-band LR4 compressor, phase-coherent parallel mix |
| XAZA DYNEQ | 3 dynamic bands (cut or boost), live curve on the CRT |
| XAZA DE-ESS | Split/wide de-esser with listen |
| XAZA TRANSIENT | Level-independent attack/sustain designer |
| XAZA MASTER | EQ → comp → stereo → sat → limiter in one window |
| XAZA SPECTRA | Dynamic spectral processor: resonances, comp/anti-comp, impact, micro-dynamics, stereo fix, reference agent |

New plugins derive from `xalza::PluginBase` (modules/xalza_core/plugin) and live in `plugins/<Name>/Plugin.cpp`.
Snapshots: `build/tests/Xaza<Name>Snapshot_artefacts/Release/Xaza<Name>Snapshot out.png` (also prints latency, output peak and a NaN check).
