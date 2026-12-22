# XAZA Precision Comp 1.3.0 (catálogo 015)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XPr1

Compresor de precisión con seis estilos de comportamiento, rango, lookahead, filtros de sidechain con escucha y auto gain. Latencia constante de 10 ms (480 muestras a 48 kHz), sea cual sea el lookahead. Diseño propio: no se copia código, aspecto, nombres de estilos ni presets de ningún producto.

## Botón READ THE SOURCE
Reconoce si suena voz, bajo, batería o mezcla y ajusta el compresor para ello. Pulsa el botón, dale al play y espera 8 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Style**: Clean (pico, un polo), Bus (RMS 10 ms, release más lento con mucha reducción), Vocal (RMS 3 ms, dos etapas), Bass (RMS 25 ms, dos etapas), Punch (pico, dos etapas: ataque redondeado), Opto (RMS 10 ms, release todavía más lento con mucha reducción).
- **Threshold** −60 … 0 dB, **Ratio** 1 … 20:1, **Knee** 0 … 24 dB, **Range** 0 … 60 dB (reducción máxima).
- **Attack** 0,05 … 250 ms, **Release** 10 … 2500 ms, **Lookahead** 0 … 10 ms.
- **SC HPF** Off / 20 … 1000 Hz, **SC LPF** Off / 200 Hz … 20 kHz, **SC Listen** (escucha del sidechain filtrado).
- **Stereo Link** 0 … 100 %. **Auto Gain** (+½ de la reducción estática a 0 dBFS). **Output** −24 … +24 dB, **Mix**. Bypass con fundido. 8 presets.

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Bajo la rodilla: salida = entrada retrasada 480 muestras, bit a bit, en los 6 estilos y con lookahead 0 … 10 ms.
- Curva con rango 12 dB y auto gain (+6,00 dB): error 0,0000 dB frente a la fórmula en los 6 estilos.
- Lookahead 5 ms: la reducción empieza 240 muestras (5 ms) antes del escalón; pico de salida −28,31 dBFS frente a −0,59 dBFS sin lookahead (ataque 1 ms). Con lookahead la señal baja ya antes del transitorio (se ve en la gráfica).
- SC HPF 500 Hz: 50 Hz pasa de −13,08 dB de ganancia a 0,00 dB. SC LPF 1 kHz: 10 kHz de −13,10 dB a 0,00 dB. Escucha: −40,01 dB, igual que el filtro.
- Release de 24 a 3 dB (200 ms): Clean 415,9 ms, Bus 765,9 ms, Opto 1115,9 ms, iguales a sus fórmulas.
- Link 0 %: canal bajo sin cambio; 100 %: igual reducción en los dos canales.
- Mix 0 = entrada retrasada exacta; salida idéntica con bloques de 512, 37 y 1 muestras en los 6 estilos.
- CPU a 48 kHz: 0,6–0,9 % de un núcleo. ASan/UBSan limpio. pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
