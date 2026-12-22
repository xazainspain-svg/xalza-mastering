# Changelog
## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «LOUDNESS RADAR: ONE TURN IS ONE MINUTE, THE DASHED CIRCLE IS THE TARGET».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: control de emisión con dígitos ámbar. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 (2026-12-22)
Primera versión: M/S/I/LRA/máximos/true peak/pico de muestra/PLR, objetivos de entrega, historial, reset/pausa/reset al reproducir. Usa `LoudnessMeter` y `TruePeakDetector` de XazaDSP Core.
