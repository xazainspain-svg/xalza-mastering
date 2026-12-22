# XAZA Step EQ 1.3.0 (catálogo 003)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XSt1

EQ de mastering con todos los controles por pasos fijos (recall exacto entre sesiones y entre canales): filtro paso alto, estantería grave, tres campanas solapadas (Low / Mid / High), estantería aguda y filtro paso bajo. Dos juegos de ajustes A y B: Linked, Dual L/R o Mid/Side. Fase mínima, latencia 0. Diseño propio: no se copia código, aspecto, marca ni presets de ningún producto.

## Botón EVEN LEFT AND RIGHT
Mide la diferencia de tono entre izquierda y derecha y las hace coincidir. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles (por juego A / B)
- **High-pass** Off / 10 … 160 Hz y **Low-pass** Off / 40 … 8 kHz (12 dB/oct).
- **Low Shelf** 20 … 400 Hz, ganancia ±16 dB en pasos de 0,5 dB, forma Soft / Normal / Firm.
- **Low** 16 … 500 Hz, **Mid** 200 Hz … 8 kHz, **High** 1 … 25 kHz: ganancia ±16 dB (0,5 dB), ancho Q 0,35 … 4 (8 pasos).
- **High Shelf** 1,6 … 20 kHz, ganancia y forma.
- Frecuencias de la serie de tercios de octava ISO 266.
- Globales: **Channels** Linked / Dual L/R / Mid/Side, **Bell Q** Constant / Proportional (Q × (1 + |g|/12)), **Output** ±12 dB (0,5 dB), botones A / B y COPY A > B. Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Todo a 0 / filtros Off: salida = entrada bit a bit en Linked, Dual y Mid/Side.
- Curva procesada (respuesta al impulso, 7 secciones activas) frente al diseño, 20 Hz … 18 kHz: 0,00000 dB (constante y proporcional).
- 105 pasos de la campana Mid (±16 dB, 200 Hz … 8 kHz, Q 0,35 … 4): ganancia en la frecuencia central = paso, error 0,000000 dB.
- Q proporcional a +12 dB: ancho a media ganancia 0,715 oct frente a 1,389 oct con Q constante.
- HPF 100 Hz: −3,01 dB a 100 Hz, 12,03 dB/oct; LPF 10 kHz: −3,01 dB.
- Dual con B plano: canal derecho bit a bit; Mid/Side con B plano y señal solo side: salida bit a bit.
- Salida idéntica con bloques de 512, 1, 37 y 256 muestras con cambios de pasos.
- CPU a 48 kHz: 0,13–0,14 % de un núcleo (0,39 % cambiando pasos continuamente). ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
