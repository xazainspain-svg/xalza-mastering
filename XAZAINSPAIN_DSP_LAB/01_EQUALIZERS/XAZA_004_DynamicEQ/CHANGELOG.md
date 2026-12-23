# CHANGELOG — XAZA Dynamic EQ

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «SIX BANDS: SIZE = LEVEL, HEIGHT = GAIN MOVEMENT». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **TAME THE LOUD NOTES**: localiza las zonas que saltan en las notas fuertes y las sujeta solo en ese momento. Escucha 10 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «SIX BANDS: SIZE = LEVEL, HEIGHT = GAIN MOVEMENT».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: naranja eléctrico que late sobre azul marino. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 6 bandas, campanas/estanterías dinámicas (umbral, ratio, rango ±, ataque, release), ruta Stereo/Mid/Side, curva estática y dinámica, barras de ganancia dinámica. Tests 7/7, ASan/UBSan limpio, pluginval nivel 10 (Linux) 5 de 6 pasadas (ver TEST_REPORT).
