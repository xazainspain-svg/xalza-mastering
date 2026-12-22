# Changelog
## 1.3.0 — 2026-12-22
- Botón nuevo **RECORD HOT, NO OVERS**: prepara la grabación para ir alta sin pasarse, con latencia cero. Escucha 8 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «ZERO OR ONE: BLACK BARS ARE THE WAVE, SOLID BLOCKS ARE CLIPPED SAMPLES».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: blanco y negro absoluto: cero latencia, cero adornos. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 4 curvas, latencia 0 (Off) u oversampling IIR 2x/4x/8x de fase mínima, Mix, Delta, Gain Match, 8 presets.
