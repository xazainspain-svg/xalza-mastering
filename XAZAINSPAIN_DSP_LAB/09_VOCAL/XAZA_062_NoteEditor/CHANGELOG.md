# Changelog
## 2.1.0 — 2026-12-23
- Visualizador en 3D: «YOUR VOICE WRITTEN ON THE STAVE; THE HARMONY FOLLOWS IN COLOUR». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 2.0.0 — 2026-12-22
- Detector y segmentación nuevos (motor común con 061): sin saltos de octava ni notas partidas por el vibrato.
- **FIX TAKE**: afina la toma entera en un clic (busca la tonalidad si la escala es Chromatic). **CHECK NEXT**: salta de una nota dudosa a la siguiente.
- **MIDI**: arrastrar la melodía a una pista del host, o guardarla como archivo.
- Key y Scale, Vibrato, cortar y unir notas, deshacer y rehacer, menú con el botón derecho.
- Grabar otra vez una parte sustituye solo esa parte. Parámetros con los mismos identificadores; se añaden `key`, `scale` y `vibrato`.
- El sonido y las notas detectadas cambian respecto a 1.2.0.

## 1.2.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «YOUR VOICE WRITTEN ON THE STAVE; THE HARMONY FOLLOWS IN COLOUR».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.1.0 — 2026-12-22
- Identidad visual propia: partitura en tinta azul. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: grabación de la toma, segmentación en notas, mover notas, Pitch Centre, Pitch Drift, formantes, guardado en el proyecto, 8 presets.
