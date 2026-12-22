# ALGORITMO — XAZA AB Compare

1. **Señales.** A = bus principal; B = bus "Reference" (sidechain; mono se duplica; sin bus = silencio y aviso).
2. **Medida.** Dos `LoudnessMeter` del Core (K-weighting, momentáneo 400 ms, corto plazo 3 s, integrado con puertas −70 / −10) y dos `TruePeakDetector` (sobremuestreo hasta ≥192 kHz) sobre las entradas sin igualar, con NaN/inf a 0.
3. **Igualación (solo B).** En cada segmento de 100 ms (rejilla por número de muestras, independiente del bloque):
   - Short-Term: si ambos lados están activos (ST > −70 LUFS y momentáneo ≥ ST − 10), guarda g = ST_A − ST_B; si no, mantiene el último valor.
   - Integrated: si ambos integrados > −70, g = I_A − I_B.
   - Objetivo = g + Trim (g limitado a ±24 dB). La ganancia se desliza en dB en 200 ms.
4. **Salida.** out = A + x·(g·B − A), x = rampa lineal 0→1 del fundido. Mono opcional después. Con x = 0 sin rampa y sin Mono, el buffer no se escribe.
5. **Vista.** A y g·B se copian a dos anillos SPSC; el editor usa el analizador de 059 (FFT 8192 Hann, 600 ms, 1/6 oct, 4,5 dB/oct).
