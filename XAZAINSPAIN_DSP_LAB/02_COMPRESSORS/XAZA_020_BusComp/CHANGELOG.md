# CHANGELOG — XAZA Bus Comp

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «FIVE LINES, ONE STATION: THE REDUCTION BRINGS THE TRAINS TOGETHER». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **BREATHE IN TIME**: mide el tempo y hace que el compresor respire con él. Escucha 10 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «FIVE LINES, ONE STATION: THE REDUCTION BRINGS THE TRAINS TOGETHER».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: plano de metro: varias líneas que llegan a una sola. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: compresor de bus enlazado, Feed-Forward / Feedback, ratio, ataque y release escalonados con Auto, SC HPF, makeup, mix, curva real, historial y aguja. Tests 5/5, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
