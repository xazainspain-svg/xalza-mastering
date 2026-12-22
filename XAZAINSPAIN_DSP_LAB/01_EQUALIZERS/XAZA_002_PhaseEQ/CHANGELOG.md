# CHANGELOG — XAZA Phase EQ

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «INPUT AGAINST OUTPUT IN FOUR REGIONS: A LINE IS IN PHASE, A RING IS TURNED».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: dos ondas en contrafase sobre violeta nocturno. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 6 bandas (Bell, shelves, cortes 12–48 dB/oct, Notch), ruta Stereo/Mid/Side por banda, modos de fase Minimum / Linear / Mixed con Blend, Output, curva con nodos arrastrables y recuadro fijo de valores. Tests 7/7, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
