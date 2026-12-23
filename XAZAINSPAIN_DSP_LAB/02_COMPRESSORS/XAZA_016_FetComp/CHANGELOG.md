# CHANGELOG — XAZA FET Comp

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «EVERY FAST REDUCTION JUMPS THE GAP». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **KEEP THE SNAP**: aprieta el cuerpo de la batería y deja pasar el primer instante de cada golpe. Escucha 6 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «EVERY FAST REDUCTION JUMPS THE GAP».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: amarillo de alta tensión: rápido y sin adornos. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: Input contra umbral fijo, ratios 4/8/12/20 y All, ataque 20–800 µs, release 50–1100 ms, Color (tanh 4x + ADAA), Output, Mix, curva, historial y aguja. Tests 6/6, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
