# Changelog
## 1.4.0 — 2026-12-23
- Visualizador en 3D: «ONE FIRE PER BAND: THE DRIVE FEEDS THE FLAMES». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **EVEN HEAT**: calienta cada banda por igual, para que el bajo no se coma la saturación. Escucha 6 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «ONE FIRE PER BAND: THE DRIVE FEEDS THE FLAMES».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: brasa: cada banda se pone al rojo. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 (2026-12-21)
Primera versión: 2–4 bandas LR4 con compensación de fase, 5 curvas con ADAA, sobremuestreo 2x/4x/8x de latencia constante, Even (pares), compensación de nivel de pequeña señal, mix/trim/solo por banda, mix global y delta, 9 presets. Core 1.2.0 (`MultibandSplitter::setCrossover`).
