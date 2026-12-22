# ALGORITMO — XAZA Tube Opto Comp

1. **Canales.** Link: L y R. M/S: M = (L+R)/2, S = (L−R)/2 (al final L = M+S, R = M−S).
2. **Detector.** s = HPF(v) si SC HPF ≥ 20 Hz. P ← s² + a·(P − s²) (5 ms); L = 10·log10(P) (Link: máximo).
3. **Curva.** G = compressorGainDb(L, T, R, 10).
4. **Memoria.** m ← 1 + a_c·(m − 1) si G < −1 dB (τ 2 s); si no m ← a_d·m (τ 5 s).
5. **Suavizado (dB).** Si G < y: y ← G + a_att·(y − G). Si no: y ← G + exp(−1/(Release·(1 + 4m)·fs))·(y − G).
6. **Color.** Camino limpio: u = v·10^(y/20) (tras M/S) retrasado 47 muestras. Camino de color a 4x (48 coeficientes por fase, corte 0,95): (tanh(1,5·v + 0,225) − tanh(0,225)) / (1,5·sech²(0,225)) con ADAA de 1.er orden. La diferencia pasa por un bloqueador de DC de 5 Hz y se multiplica por Colour.
7. **Salida.** o = d + Mix·(w·Output − d), d = entrada retrasada 47 muestras. Threshold, Colour, Output y Mix con rampa de 20 ms. Proceso en trozos de 32 muestras.
