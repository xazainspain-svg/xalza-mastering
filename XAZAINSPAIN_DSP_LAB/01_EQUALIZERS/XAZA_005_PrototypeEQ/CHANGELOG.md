# CHANGELOG — XAZA Prototype EQ

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «POLAR DRAWING: ANGLE = FREQUENCY, RADIUS = GAIN».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: plano técnico: líneas blancas sobre azul cianotipo. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 8 bandas, 9 tipos, cortes Butterworth / Bessel / Chebyshev 0,5 dB / Linkwitz-Riley de 6 a 48 dB/oct, estanterías de 6 o 12 dB/oct, rutas Stereo/Left/Right/Mid/Side. Tests 7/7 (94 aserciones), ASan/UBSan limpio, pluginval nivel 10 (Linux) 4/4.
