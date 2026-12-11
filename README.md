# Xalza Mastering

Colección de plugins de mastering (VST3 / AU / Standalone) en C++ con JUCE 9.

| Plugin | Estado |
|---|---|
| Xalza Limiter | true-peak (4x), look-ahead 1.5 ms, clipper suave previo, release automático, enlace estéreo, delta, A/B a igual nivel |
| Xalza Meter | LUFS M/S/I, LRA, true peak, objetivos de plataforma |

## Compilar

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # descarga JUCE 9.0.7
cmake --build build --config Release
```

Con JUCE local: `-DXALZA_JUCE_PATH=/ruta/a/JUCE`. El CI (GitHub Actions) compila Windows y macOS (universal) y ejecuta los tests de DSP.

## Estructura

- `modules/xalza_core` — DSP y UI compartidos (LoudnessMeter, TruePeakMeter, LookaheadLimiter, SoftClipper, Crossover multibanda LR4, M/S, LookAndFeel)
- `plugins/*` — un directorio por plugin
- `tests` — tests de DSP (`XalzaCoreTests`)

macOS: las builds no están firmadas todavía; hay que quitar la cuarentena (`xattr -dr com.apple.quarantine`).
