# XAZA Tonal Balance 1.3.0 (catálogo 022)
XAZAINSPAIN AUDIO TECHNOLOGIES · VST3 / AU / Standalone · código XTb1

Procesador tonal adaptativo: mide el balance espectral a largo plazo en tercios de octava y lo acerca, despacio y con límites, a una pendiente objetivo. Corrige la forma, no el nivel. Latencia fija N (2048 a 44,1/48 kHz = 46,4/42,7 ms; 4096 a 88,2/96; 8192 a 176,4/192).

## Botón KEEP MY TONE, FIX THE BUMPS
Respeta tu inclinación de tono y corrige solo los bultos. Pulsa el botón, dale al play y espera 12 s: ensaya sobre tu audio con su propio motor, mueve sus mandos y explica en una frase qué ha hecho. BEFORE / AFTER compara con tus ajustes. Código en `GUI/Assistant.h`.

## Controles
- **Amount** (0–100 %): qué parte de la diferencia con el objetivo se corrige.
- **Target Tilt** (−6 … +3 dB/oct): pendiente objetivo de los niveles por tercio de octava (0 = ruido rosa). Valor por defecto −3 dB/oct: elección de diseño (HIPÓTESIS de partida para música mezclada), ajústalo a tu referencia.
- **Max Boost / Max Cut** (0–12 dB): límites por frecuencia.
- **Speed** (0,2–20 s): promedio del análisis. **Resolution** (0,33–3 oct): suavizado de la corrección en frecuencia.
- **Low / High** (bordes de 4.º orden), **Gate** (−80 … −20 dBFS: por debajo, el análisis se congela) y **Hold** (congela la curva).
- **Mix** alineado, **Delta**, **Output**, Bypass con fundido de 20 ms y latencia compensada. 9 presets.
- Vista: diferencia medida con el objetivo por tercio (barras), objetivo (verde) y corrección aplicada (ámbar).

## Resultados (MEDIDO, Linux x64; detalle en TEST_REPORT.md)
- Latencia exacta N; con Amount 0 la salida es la entrada retrasada (error 0).
- Ruido blanco (+3,01 dB/oct) con objetivo +3: corrección máxima 0,27 dB; salida frente a entrada 100 Hz–10 kHz ≤ 0,13 dB.
- Ruido blanco con objetivo 0: pendiente 100 Hz–10 kHz de +3,01 a +0,11 dB/oct (Amount 100 %) y +1,56 (50 %).
- Límites +2 / −3 dB respetados (−3,000 … +2,000 dB).
- Silencio bajo el Gate y Hold no mueven la curva (< 0,001 dB).
- CPU: 1,55 % de un núcleo a 48 kHz (4,9 % a 192 kHz). pluginval nivel 10 OK.

## Compilar
`cmake -S . -B build && cmake --build build --config Release` (JUCE 9.0.7 se descarga si no se pasa `-DXAZA_JUCE_PATH`).
