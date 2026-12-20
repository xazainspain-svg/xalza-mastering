# CHANGELOG — XazaDSP Core

## 1.0.0 — 2026-12-20
- Primera versión (13 cabeceras, ver README). Conceptos portados y reescritos sin JUCE a partir del módulo
  `xalza_core` del repositorio (sobremuestreador de latencia entera, ADAA, medidores) y ampliados.
- ADAA: ecualizador de caída minimax (3 taps ≥4x, 7 taps a 2x) en lugar del corrector fijo [-1/8, 5/4, -1/8].
- `dot()` con 8 sumas parciales: ×3 de velocidad en sobremuestreo y true peak sin -ffast-math.
