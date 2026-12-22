# CHANGELOG — XazaDSP Core

## 1.3.0 — 2026-12-22
- `VoiceTuning.h` (`xaza::voice`): motor de tono de voz de 061 y 062 (detector, tonalidad, control, afinado, armonías). No se incluye desde `XazaDSP.h`.

## 1.2.0 — 2026-12-21
- `MultibandSplitter::setCrossover()`: mueve un cruce sin reiniciar el estado (automatización suavizada), usado por 031.

## 1.1.0 — 2026-12-21
- `MatchedFilter.h`: prototipos analógicos (campana, estanterías, pasos 1.º/2.º orden, banda, tilt) y diseño "matched" en magnitud (polos por invarianza al impulso, ceros ajustados en DC/Nyquist/corte; doble cero en paso alto).
- `exactlyEqual()` en Common.h. Prueba nueva (19 grupos).

## 1.0.0 — 2026-12-20
- Primera versión (13 cabeceras, ver README). Conceptos portados y reescritos sin JUCE a partir del módulo
  `xalza_core` del repositorio (sobremuestreador de latencia entera, ADAA, medidores) y ampliados.
- ADAA: ecualizador de caída minimax (3 taps ≥4x, 7 taps a 2x) en lugar del corrector fijo [-1/8, 5/4, -1/8].
- `dot()` con 8 sumas parciales: ×3 de velocidad en sobremuestreo y true peak sin -ffast-math.
