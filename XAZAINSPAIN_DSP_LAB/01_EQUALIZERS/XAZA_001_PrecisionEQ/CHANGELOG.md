# CHANGELOG — XAZA PRECISION EQ

## 1.0.0 — 2026-12-21
- Primera versión: motor `xaza::eq::Engine` sobre XazaDSP Core 1.1.0 (nuevo `MatchedFilter.h`).
- 8 bandas: Bell, Low/High Shelf, Low/High Cut 6–96 dB/oct, Notch, Tilt; ruta Stereo/Mid/Side/Left/Right.
- Diseños "matched" al prototipo analógico, fase mínima, latencia cero.
- Automatización con interpolación de coeficientes por muestra; cambios discretos con fundido; independiente del bloque.
- Auto gain estático K-ponderado; bypass con fundido de 20 ms.
- Plugin JUCE (VST3 + Standalone; AU en macOS): nodos arrastrables, analizador FFT, interfaz escalable, 8 presets.
- Pruebas: 9 grupos Catch2, pluginval nivel 10, mediciones reproducibles.
