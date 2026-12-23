# CHANGELOG — XAZA Phase EQ

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «INPUT AGAINST OUTPUT IN FOUR REGIONS: A FLAT RIBBON IS IN PHASE, A SPRING IS TURNED». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **CUT THE RUMBLE**: busca la nota más grave y corta por debajo de ella el ruido que solo gasta volumen. Escucha 8 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «INPUT AGAINST OUTPUT IN FOUR REGIONS: A LINE IS IN PHASE, A RING IS TURNED».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: dos ondas en contrafase sobre violeta nocturno. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 6 bandas (Bell, shelves, cortes 12–48 dB/oct, Notch), ruta Stereo/Mid/Side por banda, modos de fase Minimum / Linear / Mixed con Blend, Output, curva con nodos arrastrables y recuadro fijo de valores. Tests 7/7, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
