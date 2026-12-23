# CHANGELOG — XAZA PRECISION CLIP

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «PHOSPHOR: *INPUT* OVER THE *OUTPUT*; WHAT IS CUT OFF STANDS OUT». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **SHAVE THE PEAKS**: recorta tanto pico como se puede antes de que se oiga. Escucha 6 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «PHOSPHOR: *INPUT* OVER THE *OUTPUT*; WHAT IS CUT OFF GLOWS».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: osciloscopio de fósforo verde. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-20
- Primera versión: motor `xaza::clip::Engine` sobre XazaDSP Core 1.0.0.
- 5 curvas (Hard, Knee variable, Cubic, Tanh, Sigmoid) + asimetría con eliminación de CC solo en la distorsión.
- Sobremuestreo FIR de fase lineal 1/2/4/8/16x con latencia constante; ADAA de primer orden con ecualizador de caída.
- Guardián de true peak de 2 etapas; Delta, Mix, Gain Match, L/R o M/S; bypass con latencia compensada.
- Plugin JUCE (VST3 + Standalone; AU en macOS) con interfaz propia escalable 60–200 %; 8 presets de fábrica.
- Pruebas: 9 grupos Catch2 del motor, pluginval nivel 10, mediciones reproducibles (Benchmarks/measure.py).
