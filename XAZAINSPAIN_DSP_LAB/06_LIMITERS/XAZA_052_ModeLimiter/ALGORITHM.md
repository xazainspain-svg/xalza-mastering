# Algoritmo — XAZA Mode Limiter

Por canal, u = x · dB(Input). Detector d:
- ISP off: |u| retardada T (T = latencia del detector true peak, 16 muestras).
- ISP on: máximo de |u| y de los valores interpolados (TruePeakDetector del Core, ≥ 4x hasta ≥ 192 kHz), también retardado T.
Modos: Modern L = 1,5 ms, Classic 5 ms, Aggressive 0,3 ms con release × 0,5: gd = min(1, techo/d). Soft 1,5 ms: z = d/techo, f(z) = z si z ≤ 0,5, si no 0,5 + 0,5·tanh((z − 0,5)/0,5); gd = f(z)/z (f < 1, el techo se mantiene).
Cada modo lee d retardado (Lmax − L), alineado con u retardada Lmax + T. Las 8 ganancias (4 modos × ISP off/on) corren siempre: cambiar no deja pasar excesos.
Ganancia de lookahead (como 045–051): gm = mínimo de gd en L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en L muestras. y = g · u retardada (Lmax + T).
Link: cada canal hacia la ganancia menor. Delta = u retardada − y. Sonoridad: LoudnessMeter del Core. Continuos suavizados 20 ms en bloques de 32.
