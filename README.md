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
