# XAZA Vocal Leveler 1.4.0 (catálogo 072)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XVl1

Cadena de voz de un solo gesto: puerta/expansor, compresor de un control con make-up automático y techo de pico con anticipación de 2 ms. Diseño propio; inspiración solo funcional (catálogo 072: compresor/puerta/nivelador de voz de un control). No se copia código, curvas, aspecto, marca ni presets de ningún producto.

## Botón VOICE READY TO MIX
Deja la voz lista para mezclar: puerta, compresión y −18 LUFS. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Gate** (−80 = Off … −20 dBFS RMS): por debajo, la ganancia cae 3 dB por dB, máximo 40 dB. Abre en 0,5 ms; cierra tras 50 ms de mantenimiento con constante 80 ms.
- **Compression** 0–100 %: umbral 0 → −36 dBFS RMS y ratio 1:1 → 6:1 a la vez, rodilla 12 dB. 0 % = sin compresión (exacto).
- **Release** Fast 60 / Medium 150 / Slow 400 ms. **Auto Makeup**: devuelve la reducción a −18 dBFS RMS.
- **Ceiling** −12…0 dBFS: limitador de pico con anticipación 2 ms (latencia 96 muestras @48k, informada al host). **Output** ±12 dB (antes del techo). **SC HPF** Off/80/120/180 Hz (solo detector). Bypass alineado con la latencia. 8 presets.
- Pantalla: curva estática (RMS) con umbral, puerta y techo; historial de reducción; aguja de 300 ms; lecturas de pico, compresor, puerta y techo.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Curva estática (seno 1 kHz, compresión 0/40/100 %, −50…−3 dBFS RMS): desviación máxima 0,046 dB.
- Make-up: −18 dBFS RMS de entrada → −18,007 (40 %) y −18,046 dBFS RMS (100 %).
- Puerta a −50: −70 → −40,00 dB; −60 → −29,80 (previsto −30); −52 → −5,80 (previsto −6).
- Neutro (0 %, puerta off, techo 0): salida = entrada retrasada 96 muestras, diferencia 0.
- Techo −1 / −6 dB con ruido de pico 0 dBFS y +12 dB: pico de salida −1,000000 / −6,000000 dBFS (nunca por encima).
- Puerta: empieza a cerrar a 73,2 ms (previsto 73,0 = caída del detector + 50 ms); reabre en 1,83 ms.
- Release 90 %: 152 / 359 / 935 ms (previsto ln10·τ = 138 / 345 / 921 ms). Bloques 480/37 idénticos; mono = estéreo idéntico. CPU ≈ 0,6 % @48 kHz.

## Limitaciones
- El techo es de pico de muestra, no true peak (para entrega con true peak usar 045).
- Valores de diseño (pendientes, tiempos, referencia −18 dBFS) = HIPÓTESIS propias. Probado con señales sintéticas (NO VERIFICADO en DAW ni a oído).

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
