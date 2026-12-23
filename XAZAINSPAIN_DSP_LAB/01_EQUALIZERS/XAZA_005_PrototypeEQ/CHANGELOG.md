# CHANGELOG — XAZA Prototype EQ

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «TWO CAMS ON ONE SHAFT: UPPER = GAIN, LOWER = OUTPUT; ANGLE = FREQUENCY». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **FRAME THE SOUND**: encuentra dónde empieza y acaba el sonido y filtra lo que sobra a ambos lados. Escucha 8 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «POLAR DRAWING: ANGLE = FREQUENCY, RADIUS = GAIN».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: plano técnico: líneas blancas sobre azul cianotipo. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 8 bandas, 9 tipos, cortes Butterworth / Bessel / Chebyshev 0,5 dB / Linkwitz-Riley de 6 a 48 dB/oct, estanterías de 6 o 12 dB/oct, rutas Stereo/Left/Right/Mid/Side. Tests 7/7 (94 aserciones), ASan/UBSan limpio, pluginval nivel 10 (Linux) 4/4.
