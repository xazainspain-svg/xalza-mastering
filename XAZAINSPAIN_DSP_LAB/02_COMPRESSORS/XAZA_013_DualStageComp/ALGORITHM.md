# ALGORITMO — XAZA Dual Stage Comp

1. **Canales.** Link: L y R. M/S: M = (L+R)/2, S = (L−R)/2 (al final L = M+S, R = M−S).
2. **Etapa 1.** P ← v² + a·(P − v²) (10 ms); L1 = 10·log10(P) (Link: máximo de los dos). G1 = compressorGainDb(L1, T1, 2, 12). Seguidor rápido f (ataque 10 ms, release 60 ms) y lento s (ataque 300 ms, release 1,5 s) hacia G1; g1 = on1·(0,6·f + 0,4·s); u = v·10^(g1/20).
3. **Etapa 2.** L2 = 20·log10|u| (Link: máximo). G2 = compressorGainDb(L2, T2, R2, 3). g ← G2 + a·(g − G2) (ataque si G2 < g, si no release); u ← u·10^(on2·g/20).
4. **Color.** Camino limpio: u retrasado 47 muestras. Camino de color: u a 4x (48 coeficientes por fase, corte 0,95), y = (tanh(v + b) − tanh(b)) / sech²(b), b = 0,2 (Warm) o 0 (Iron), ADAA de 1.er orden, diezmado. La diferencia (color − limpio) pasa por un bloqueador de DC de 5 Hz. Un cambio baja el color en 20 ms, cambia la curva y lo vuelve a subir.
5. **Salida.** o = d + Mix·(w·Output − d), d = entrada retrasada 47 muestras. Umbrales, on/off, Output y Mix con rampa de 20 ms. Proceso en trozos de 32 muestras.
