# XAZA Harmonic Generator 1.3.0 (catálogo 029)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XHg1

Generador de armónicos para mastering: añade 2.º, 3.º, 4.º y 5.º armónico con un nivel ajustable para cada uno, medido y exacto en un nivel de referencia. Por debajo de la referencia la distorsión baja con el nivel (como en un circuito real); el resto de la señal pasa intacta. Sobremuestreo 4x sin alias en la banda de audio. Diseño propio: no se copia código, circuito, aspecto, marca ni presets de ningún producto.

## Botón BASS ON SMALL SPEAKERS
Hace que el bajo se oiga en el móvil creando sus armónicos. Pulsa el botón, dale al play y espera 6 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Drive** −12 … +24 dB: fija la referencia (un seno a −Drive dBFS recibe exactamente los niveles ajustados).
- **H2, H3, H4, H5** −96 (off) … −6 dBc: nivel de cada armónico en la referencia. Pares en fase; impares invertidos (compresivos). H4 también suma al 2.º y H5 al 3.º: las barras muestran el total exacto.
- **Focus Low / High**: filtros solo en la entrada del generador (la señal seca no se toca). **Route** Stereo / Mid / Side. **Mix** 0–100 %. **Output** ±12 dB. Bypass con fundido y latencia compensada. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo apagado: salida = entrada retrasada 63 muestras (@48 kHz), bit a bit.
- Cada armónico solo en la referencia: error ≤ 0,001 dB (−12 / −30 / −50 dBc, drive 0 y 12). Mezcla −20/−30/−40/−50: medida = predicción (0,000 dB); fundamental −1,035 dB = fórmula.
- 10 dB menos de entrada: el armónico n baja exactamente n·10 dB (H2 −20, H5 −50).
- Alias de un seno de 15 kHz en la referencia: −121 dBc. Mix 50 %: H2 −26,02 dBc. Route Side: L+R intacto (4,9·10⁻⁸). Focus HP 1 kHz: tono de 100 Hz con H2 −102 dBc.
- Bloques de cualquier tamaño: salida idéntica. CPU 1,3 % de un núcleo @48 kHz. ASan/UBSan limpio. pluginval nivel 10: 4/4 SUCCESS.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
