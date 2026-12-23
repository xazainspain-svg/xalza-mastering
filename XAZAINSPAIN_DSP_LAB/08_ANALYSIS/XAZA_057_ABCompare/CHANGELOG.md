# CHANGELOG — XAZA AB Compare

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «BUTTERFLY: LEFT WING *A*, RIGHT WING *B*; EQUAL MIXES MAKE EQUAL WINGS». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **WHAT IS DIFFERENT?**: iguala el volumen de las dos mezclas y dice en qué se diferencian. Escucha 12 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «BUTTERFLY: LEFT WING *A*, RIGHT WING *B*; EQUAL MIXES MAKE EQUAL WINGS».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: a azul contra B naranja. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: A (entrada) / B (sidechain) con fundido, igualación Short-Term / Integrated sobre B, trim, mono, medidores BS.1770-4 + true peak + PLR por lado, espectro superpuesto y diferencia. Tests 6/6, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
