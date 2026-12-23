# XAZA Parallel Dyn EQ 1.4.0 (catálogo 010)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPd1

EQ dinámico construido como red paralela: cada banda es un filtro fijo multiplicado por una ganancia que se suma a la señal, así la ganancia dinámica cambia muestra a muestra sin rediseñar filtros. Cada banda puede detectar sobre la propia señal o sobre la entrada de sidechain externa, se puede escuchar en solo, y hay un compresor de banda ancha a la salida. Fase mínima, latencia 0. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto.

## Botón MAKE ROOM FOR THE VOICE
Hace sitio en la música para la voz, solo mientras canta (con sidechain). Con la guía en el sidechain: pulsa el botón, dale al play y espera 10 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- Por banda (6): **On**, **Type** (Bell, Low Shelf, High Shelf en paralelo; Low Cut, High Cut en serie), **Route** Stereo / Mid / Side, **Freq**, **Gain** ±24 dB, **Q**, **Slope** de cortes.
- Dinámica por banda: **Threshold**, **Ratio**, **Range** (± dB), **Attack**, **Release**; **EXT SC** (detecta en la entrada sidechain filtrada por la banda); **SOLO** (escuchar la región de la banda).
- **Wideband Comp**: On, Threshold, Ratio, Attack, Release, Makeup (RMS 5 ms, rodilla 6 dB) con medidor de reducción.
- **Output** ±24 dB. Bypass con fundido. 8 presets (incluye bajo que se aparta del bombo por sidechain).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo a 0 y compresor apagado: salida = entrada bit a bit.
- Campanas: ganancia exacta en f (procesado, ±12 dB, 60 Hz–8 kHz, error < 0,0001 dB). Estanterías: exactas en DC / Nyquist.
- Interacción entre bandas solapadas (1 kHz −12 dB junto a 2 kHz +6 dB, Q 1): en 2 kHz queda +5,11 dB en paralelo frente a +4,54 dB con las mismas campanas en serie.
- Banda dinámica con tono estable: ganancia = estática + cantidad de compresión dentro de 0,04 dB. Sidechain: clave fuerte en la banda → −12,00 dB (Range −12); clave fuera de banda o silenciosa → 0,00 dB.
- Solo: región de la banda a 0,000 dB, tono una década abajo −26 dB. Compresor: curva estática dentro de 0,04 dB.
- Bloques de cualquier tamaño: salida idéntica (con dinámica, sidechain y compresor). CPU a 48 kHz ≈ 0,3 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10: 10 de 12 pasadas SUCCESS; 2 cortes durante Fuzz parameters (K-020, igual que K-019 de 004).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
