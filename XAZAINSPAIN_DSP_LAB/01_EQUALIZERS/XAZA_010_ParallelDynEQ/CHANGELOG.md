# CHANGELOG — XAZA Parallel Dyn EQ

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «ELASTIC CLOTH: EVERY BAND PULLS OR PUSHES IT WHERE IT WORKS». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **MAKE ROOM FOR THE VOICE**: hace sitio en la música para la voz, solo mientras canta (con sidechain). Escucha 10 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «ELASTIC MESH: EVERY BAND PULLS OR PUSHES THE THREADS WHERE IT WORKS».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: negro tejido con magenta y lima en anillos de LED. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: red paralela dinámica de 6 bandas, sidechain externo por banda, solo, compresor de banda ancha. Tests 8/8, ASan/UBSan limpio, pluginval nivel 10 (Linux).
