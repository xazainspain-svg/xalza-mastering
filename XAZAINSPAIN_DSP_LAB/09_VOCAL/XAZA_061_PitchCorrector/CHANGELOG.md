# Changelog
## 2.3.0 — 2026-12-23
- **Live** casi inmediato: latencia de 8,2 a 0,5 ms (Alto/Tenor), retardo real medio de 8,5 a 3,1 ms con la voz de prueba.
- Classic afina hasta 1,6 st solo con velocidad de lectura, sin recolocar periodos (escalas pentatónicas).
- Sin Live ni Classic el sonido no cambia. Identificadores de parámetros sin cambios.

## 2.2.0 — 2026-12-22
- Nuevo botón **Classic** (parámetro `classic`) y preset Classic Effect: la nota objetivo es siempre la más cercana. Con Classic apagado el sonido no cambia.

## 2.1.0 — 2026-12-22
- Nuevo: dos voces de armonía que se mueven con la melodía dentro de la tonalidad (doble, 3.ª, 4.ª, 5.ª, 6.ª, octava), con nivel y panorama; página HARMONY y 6 presets.
- El motor pasa a `00_CORE/include/xazadsp/VoiceTuning.h`, compartido con 062.
- Con las armonías en Off solo cambia que una voz ya afinada sale idéntica a la entrada (antes −110 dB). Identificadores de parámetros sin cambios; se añaden `h1*` y `h2*`.

## 2.0.0 — 2026-12-22
- Detector nuevo: corregidos los saltos de octava (hasta el 11 % de los marcos en 1.1.0).
- Afinado sin pérdida de agudos ni de nivel; transposición con nivel constante.
- Humanize conserva el vibrato; la nota objetivo ya no salta con el vibrato.
- Nuevo: modo Live, detección de tonalidad, círculo cromático, historial grande con notas objetivo.
- Los presets ya no cambian tonalidad ni escala. Identificadores de parámetros sin cambios; se añade `live`.
- El sonido cambia respecto a 1.1.0 en sesiones guardadas.

## 1.1.0 — 2026-12-22
- Identidad visual propia: voz pop: magenta y cian que encajan nota a nota. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.0.0 — 2026-12-22
- Primera versión: detector YIN, corrección por escala/MIDI, retune, humanize, flex, hard tune, vibrato natural y creado, transposición, formantes, mix alineado, 8 presets.
