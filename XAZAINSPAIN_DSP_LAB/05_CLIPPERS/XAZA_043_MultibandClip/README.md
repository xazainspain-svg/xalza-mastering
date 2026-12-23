# XAZA Multiband Clip 1.4.0 (catálogo 043)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XMb1

Clipper de tres bandas: el reparto (Linkwitz-Riley de 4.º orden, suma = pasa-todo) y los tres recortes se hacen a la tasa sobremuestreada; después, un recorte final de banda completa opcional. Cada banda tiene drive y techo; tras el recorte la banda se divide por su drive, de modo que lo que no se recorta conserva el nivel. Sobremuestreo 8x (4x a 96 kHz, 2x a 192 kHz), ADAA con antiderivada exacta. Diseño propio, inspiración solo funcional (catálogo 043): no se copia código, aspecto, marca ni presets de ningún producto.

## Botón LOUD KICK, CLEAN VOICE
Recorta graves y agudos del beat y casi no toca la zona de la voz. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Input** 0–18 dB. **XO Low** 40–500 Hz, **XO High** 1–8 kHz. Por banda: **Drive** 0–12 dB y **Ceiling** −12…0 dB. **Knee** 0–100 % (común).
- **Final Clip** Off/On y **Final Ceiling** −12…0 dBFS. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Bajo todos los techos: magnitud plana = Input, 40 Hz–18 kHz ≤ 0,0127 dB (pasa-todo de fase mínima del reparto). Latencia 63 muestras @48 kHz.
- Banda grave recortada (drive +12, techo −12): H3 de 60 Hz −11,0 dBc; IMD sobre un tono de 5 kHz −143,6 dBc.
- Techo de la banda aguda −12: 6 kHz baja de −6,02 a −9,93 dBFS; 100 Hz intacto (−20,000).
- Recorte final (techo −3, input +12, tres tonos): pico de muestra 8,87 → −2,52 dBFS.
- Alias 15 kHz −6 dBFS input +12: solo bandas, knee 50 % −97,2 dBc; con recorte final −79,3 dBc (K-026).
- Bloques de cualquier tamaño: salida idéntica. CPU 7,2 % de un núcleo @48 kHz.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
