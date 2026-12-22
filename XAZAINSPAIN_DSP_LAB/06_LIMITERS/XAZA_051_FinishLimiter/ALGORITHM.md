# Algoritmo — XAZA Finish Limiter

Por canal, v = x · dB(Input):
1. Enhance e: media cuadrática estéreo con un polo de 300 ms; subida gu = clamp((ref/RMS)^(e/2), 1, dB(6)), ref = techo − 6 dB; gu suavizada 20 ms. v ← v · gu.
2. Limitador: ganancia de lookahead (L = 2 ms) que mantiene |v| ≤ umbral; y = g · v retardada L. Umbral = techo, menos 4 LSB de la palabra de salida si hay dither.
   Ganancia de lookahead (como 045–050): gd = min(1, umbral/|d|); gm = mínimo de gd en L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en L muestras.
3. Palabra de salida (24/20/16 bit): D = 2^(1−bits); q = redondeo((y − e_s + (r1 − r2)·D) / D)·D, limitado al mayor código ≤ techo; r1, r2 uniformes [0,1) (LCG propio por canal); Shaping: e_s = error de la muestra anterior (realimentación de 1.er orden, ruido × |1 − z⁻¹|).
4. Gain Match: salida × dB(−Input) (ayuda de escucha). Delta = v retardada − y (antes de la palabra de salida).
Link: cada canal hacia la ganancia menor. Sonoridad: LoudnessMeter del Core. Continuos suavizados 20 ms en bloques de 32.
