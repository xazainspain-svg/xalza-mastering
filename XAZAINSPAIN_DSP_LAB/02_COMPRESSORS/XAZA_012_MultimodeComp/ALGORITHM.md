# ALGORITMO — XAZA Multimode Comp

1. **Canales de proceso.** Link/Dual: L y R. M/S: M = (L+R)/2, S = (L−R)/2; al final L = M+S, R = M−S.
2. **Detector.** s = HPF(v) si SC HPF ≥ 20 Hz (biquad pasa-altos Q 0,707), si no v. P ← s² + a_w·(P − s²), ventana 1 ms; L = 10·log10(P). Link: L_L = L_R = max.
3. **Curva.** G = compressorGainDb(L, T, R, K) del Core.
4. **Suavizado (dB).**
   - Clean: y ← G + a·(y − G), a = ataque si G < y, si no release.
   - Program: igual, pero en release τ = Release·(1 + |y|/12). Tiempo de g0 a g1 dB: Release·(ln(g0/g1) + (g0 − g1)/12).
   - Smooth: dos polos en serie, cada uno con τ/2 (ataque o release según el sentido de cada etapa).
5. **Salida.** o = x + Mix·(v·10^(y/20)·Output − x) (tras volver de M/S). Threshold, Output y Mix con rampa de 20 ms. Latencia 0; resultado independiente del bloque.
