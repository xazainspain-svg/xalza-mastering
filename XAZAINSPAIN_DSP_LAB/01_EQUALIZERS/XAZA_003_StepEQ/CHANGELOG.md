# CHANGELOG — XAZA Step EQ

## 1.4.0 — 2026-12-23
- Visualizador en 3D: «PEGBOARD: SOLID = OUTPUT, GLASS = TAKEN AWAY, SECOND COLOUR = ADDED». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.3.0 — 2026-12-22
- Botón nuevo **EVEN LEFT AND RIGHT**: mide la diferencia de tono entre izquierda y derecha y las hace coincidir. Escucha 8 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «PEGBOARD: LIT = OUTPUT, OUTLINED = TAKEN AWAY, SECOND COLOUR = ADDED».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: consola esmaltada en menta con mandos a pasos. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: HPF, Low Shelf, Low / Mid / High, High Shelf, LPF por pasos; juegos A/B con Linked, Dual L/R, Mid/Side; Q constante o proporcional; Output. Tests 7/7, ASan/UBSan limpio, pluginval nivel 10 (Linux) OK.
