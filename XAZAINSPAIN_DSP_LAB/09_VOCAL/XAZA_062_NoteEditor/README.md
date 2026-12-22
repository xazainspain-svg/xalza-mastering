# XAZA Note Editor 1.2.0 (catálogo 062)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XNe1

Edición de afinación por notas de una toma de voz monofónica: el plugin graba la toma sobre la línea de tiempo del host, la divide en notas y la reproduce con las notas movidas o corregidas. Diseño propio, inspiración solo funcional (catálogo 062): no se copia código, aspecto, marca ni presets de ningún producto. Motor de tono compartido con 061 (código propio).

## Uso
1. **RECORD** activado y reproducir la pista en el host: la entrada se guarda (se oye sin cambios).
2. **RECORD** desactivado: la toma se divide en notas (bloques en el rollo de piano).
3. Editar: clic selecciona (Mayús añade), arrastrar arriba/abajo mueve las notas seleccionadas a semitonos (Alt = libre), doble clic deshace una nota. Rueda = tono, Mayús+rueda o arrastrar el fondo = tiempo, Ctrl/Cmd+rueda = zoom. FIT encuadra la toma, FOLLOW sigue el cursor.
4. Reproducir: el host suena con las ediciones (las zonas sin editar son la entrada retardada exacta).

## Controles
- **Pitch Centre** 0–100 %: lleva las notas no movidas al semitono más cercano. **Pitch Drift** 0–100 %: quita la deriva lenta dentro de cada nota (media de 250 ms; el vibrato se conserva).
- **Snap / Reset Selected, Select All, Re-detect** (conserva las ediciones), **Clear Take**.
- **Formant**, **Throat**, **Formant Lock**, **Mix**, **Output**, **Input Type**. Bypass con fundido y latencia compensada. 8 presets (macros).
- La toma y las ediciones se guardan en el estado del plugin (proyecto del host).

## Resultados (MEDIDO, Linux x64, voz sintética; detalle en TEST_REPORT.md)
- Segmentación: 3 notas de 3 (con portamento inicial, legato y un golpe de 30 ms descartado); centros a ≤ 0,03 st.
- Grabación y reproducción sin ediciones: salida = entrada retardada exacta (residuo −300 dB, nulo numérico).
- Ediciones: nota 1 llevada a 69,016 (objetivo 69), nota 2 a 73,795 (objetivo 73,808).
- Pitch Drift 100 %: deriva 0,280 → 0,006 st con vibrato conservado (0,284 st).
- CPU 1,9 % de un núcleo @48 kHz reproduciendo con todo editado.

## Limitaciones
- Monofónico, una toma por instancia (20 min máx. a 100 marcos/s). Sin ARA: hay que grabar la toma reproduciendo en el host.
- No se cortan, alargan ni mueven notas en el tiempo (solo tono). Probado con voz sintética (NO VERIFICADO con voces reales).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
