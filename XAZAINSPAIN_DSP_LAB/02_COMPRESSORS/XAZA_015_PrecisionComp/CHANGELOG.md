# CHANGELOG — XAZA Precision Comp

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «CALIPER: PEAK-TO-RMS DISTANCE OF THE *INPUT* AND OF THE *OUTPUT*». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **READ THE SOURCE**: reconoce si suena voz, bajo, batería o mezcla y ajusta el compresor para ello. Escucha 8 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «CALIPER: PEAK-TO-RMS DISTANCE OF THE *INPUT* AND OF THE *OUTPUT*».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: acero cepillado de metrología con aguja roja. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: 6 estilos, Threshold, Ratio, Knee, Range, Attack, Release, Lookahead (latencia fija 10 ms), SC HPF/LPF con escucha, Stereo Link, Auto Gain, Output, Mix, curva, historial y aguja. Tests 7/7, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
