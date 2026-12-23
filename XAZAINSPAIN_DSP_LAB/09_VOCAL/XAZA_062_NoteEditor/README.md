# XAZA Note Editor 2.1.0 (catálogo 062)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XNe1

Edición de afinación por notas de una toma de voz monofónica: el plugin graba la toma sobre la línea de tiempo del host, la divide en notas y la reproduce con las notas movidas o corregidas. Diseño propio, inspiración solo funcional (catálogo 062): no se copia código, aspecto, marca ni presets de ningún producto. Motor de tono compartido con 061 (código propio).

## Uso
1. **RECORD** activado y reproducir la pista en el host: la entrada se guarda (se oye sin cambios).
2. **RECORD** desactivado: la toma se divide en notas (bloques en el rollo de piano).
3. **FIX TAKE**: elige la tonalidad (si la escala está en Chromatic), lleva cada nota a la escala y conserva el vibrato.
4. **CHECK NEXT**: selecciona la siguiente nota dudosa (desafinada o cantada entre dos notas). Si se deja como está, queda revisada.
5. Editar: clic selecciona (Mayús añade), arrastrar mueve a semitonos (Alt = libre), doble clic deshace una nota, botón derecho abre su menú (cortar, unir, notas de la escala, octavas). Rueda = tono, Mayús+rueda o arrastrar el fondo = tiempo, Ctrl/Cmd+rueda = zoom.
6. **MIDI**: arrastrar el recuadro a una pista copia la melodía afinada como notas MIDI (sinte, 808, doblaje); clic la guarda en un archivo.

## Controles
- **Key / Scale / Voice**. **Pitch Centre**: lleva las notas no movidas a la escala. **Pitch Drift**: quita la deriva lenta y conserva el vibrato. **Vibrato** 0–200 %.
- **Undo / Redo, Snap, Reset, Cut, Join, Select All, Re-detect, Clear Take**.
- **Formant**, **Throat**, **Formant Lock**, **Mix**, **Output**. Bypass con latencia compensada. La toma y las ediciones se guardan en el proyecto del host.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Voz real: 1.2.0 daba 139 notas, 31 mal (> 1 st); 2.0 da 55, 3 mal. Tras FIX TAKE, error mediano por nota 39 → 9 ct.
- Grabar y reproducir sin ediciones: salida = entrada retardada exacta (−300 dB).
- Notas movidas +4 / −5 st: ≤ 5,6 ct de principio a fin; nivel ±0,03 dB. CPU 1,7 % @48 kHz.

## Limitaciones
- Monofónico, una toma por instancia (20 min máx. a 100 marcos/s). Sin ARA: hay que grabar la toma reproduciendo en el host.
- No se cortan, alargan ni mueven notas en el tiempo (solo tono). Una sola voz real en las pruebas. Prueba en DAW pendiente (NO VERIFICADO).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
