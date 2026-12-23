# CHANGELOG — XAZA Loudness Curve

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «THE BALLOON GROWS WITH THE LOUDNESS, THE GLASS ONE IS THE INPUT». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **LOUDER, SAME PEAK**: sube la sonoridad sin subir el pico. Escucha 6 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «THE BALLOON GROWS WITH THE LOUDNESS, THE GAUGE WITH THE PEAKS».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: globo coral que se infla. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: curva cúbica/quíntica acotada con Effect, Input, Clip 0 dBFS, Output, 8x/4x/2x + ADAA, latencia 63 @48k. Tests 6/6, ASan/UBSan limpio, pluginval nivel 10 (Linux) 4/4.
