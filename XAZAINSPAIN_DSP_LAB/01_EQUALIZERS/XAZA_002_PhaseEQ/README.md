# XAZA Phase EQ 1.3.0 (catálogo 002)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPh1

EQ de mastering de 6 bandas con tres comportamientos de fase seleccionables y procesado Mid/Side por banda. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto (referencia solo funcional, ver RESEARCH.md).

## Botón CUT THE RUMBLE
Busca la nota más grave y corta por debajo de ella el ruido que solo gasta volumen. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Phase**: Minimum (biquads de magnitud ajustada, latencia 0), Linear (FIR de fase lineal, latencia fija), Mixed (mismo FIR con fase = Blend × fase mínima).
- **Blend** 0 … 100 % (solo Mixed): 0 % = lineal, 100 % = respuesta de fase mínima retrasada. El pre-eco baja al subirlo.
- 6 bandas: **On**, **Type** (Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch), **Freq** 10 Hz … 30 kHz, **Gain** ±24 dB, **Q** 0,1 … 30, **Slope** de cortes 12/24/36/48 dB/oct, **Route** Stereo / Mid / Side.
- **Output** ±24 dB. Bypass con fundido y latencia compensada. 8 presets.
- Curva: arrastrar nodos (frecuencia/ganancia), rueda = Q, doble clic = banda nueva. Recuadro fijo arriba a la izquierda con los valores de la banda elegida. Verde = mid/mono, ámbar = side (si hay bandas M/S).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Neutro: los tres modos dan la entrada (retrasada 4352 muestras en Linear/Mixed a 48 kHz), error máximo 1,5·10⁻⁸.
- Magnitud medida con respuesta al impulso frente al diseño, 50 Hz … 15 kHz: Minimum 0,0000 dB, Linear 0,0022 dB, Mixed 50 % 0,0052 dB.
- Fase desde 200 Hz: Linear = retardo puro (0,0000 rad); Mixed = Blend × fase mínima con error ≤ 0,003 rad. Por debajo de 120 Hz el error llega a 0,058 rad (Blend 50 %) y 0,116 rad (Blend 100 %) por la longitud de la ventana FIR (limitación conocida).
- Pre-eco de una campana +12 dB Q 6 a 200 Hz (energía antes del impulso / energía total de oscilación): Linear −3,03 dB, Mixed 50 % −9,05 dB, Mixed 100 % −44,61 dB, Minimum nula.
- Banda Mid +9 dB: mid +9,000 dB, side 0,0000 dB (Minimum y Linear).
- Salida idéntica con bloques de 512, 1, 37 y 256 muestras con cambios de parámetros, en los tres modos.
- Latencia Linear/Mixed: 4352 muestras a 44,1/48 kHz (98,7/90,7 ms), 8448 a 96 kHz, 16640 a 192 kHz.
- CPU (48 kHz, 4 bandas con M/S): Minimum 0,2 %, Linear/Mixed 1,6–2,3 % de un núcleo; con automatización continua 9,6–13,2 % (rediseño del FIR cada ~21 ms).
- ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
