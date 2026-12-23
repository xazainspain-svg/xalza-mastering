# CHANGELOG — XAZA Spectrum Analyzer

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «HEAT RELIEF: LOW NOTES IN FRONT, HIGH NOTES BEHIND, NOW AT THE RIGHT». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **NAME WHAT I SEE**: pone nombre y nota a lo que se ve en el espectro. Escucha 10 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «HEAT MAP: LOW NOTES BELOW, HIGH NOTES ABOVE, NOW AT THE RIGHT».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: analizador de banco beige con tubo azul. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: FFT 4096–32768 Hann, promedio exponencial, suavizado fraccional, pendiente, canales M/S/L/R/Max, pico, largo plazo, congelar, lectura de pico con nota. Tests 6/6, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
