# XAZA Program EQ 1.4.0 (catálogo 008)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPg1

EQ de programa con frecuencias por pasos y controles separados de realce y atenuación que se pueden usar a la vez: en graves, realzar y atenuar en la misma frecuencia da una joroba por debajo y un valle por encima. Fase mínima, latencia 0. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón ADD WEIGHT, NOT MUD
Da peso a la nota del bajo sin embarrar los medios graves. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles (escala 0–10)
- **Low**: Freq 20 / 30 / 60 / 100 Hz; **Boost** (estantería de 12 dB/oct, Q 1, hasta +13,5 dB); **Atten** (estantería de 6 dB/oct, hasta −17,5 dB).
- **High Boost**: Freq 3 / 4 / 5 / 8 / 10 / 12 / 16 kHz; **Bandwidth** 0 (estrecho, Q 2,5) a 10 (ancho, Q 0,4); **Boost** hasta +16 dB.
- **High Atten**: Freq 5 / 10 / 20 kHz; **Atten** (estantería de 6 dB/oct, hasta −16 dB).
- **Output** ±12 dB. Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo a 0: salida = entrada bit a bit.
- Escalas exactas: Low Boost 1,35 dB por paso y Low Atten −1,75 dB por paso en DC; High Boost 1,6 dB por paso en f (procesado), error 0,0000 dB.
- Boost 5 + Atten 5 en graves: joroba +0,89 dB a 0,66·f y valle −2,89 dB a 1,5·f en las cuatro frecuencias.
- High Boost +9,6 dB: ancho a media ganancia 0,57 oct (estrecho) a 2,83 oct (ancho). High Atten 10 a 10 kHz: −8,37 dB en f, −0,26 dB a 1 kHz.
- Señal procesada frente a la curva diseñada: 0,00000 dB. Bloques de cualquier tamaño: salida idéntica. Salto de frecuencia 3 → 16 kHz con +16 dB: se desliza (paso máximo 1,54 dB por ms).
- CPU a 48 kHz: 0,09–0,14 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
