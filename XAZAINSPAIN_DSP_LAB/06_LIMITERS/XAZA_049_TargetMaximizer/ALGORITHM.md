# Algoritmo — XAZA Target Maximizer

Por canal, u = x · dB(Gain + ajuste automático):
1. Tres ganancias de lookahead en paralelo (Punch L = 0,5 ms, Clean 2 ms, Smooth 5 ms). El detector del estilo k lee u retardada (Lmax − L_k), así los tres quedan alineados con u retardada Lmax = 5 ms.
2. y = g_estilo · u retardada Lmax ⇒ |y| ≤ techo exacto en cualquier estilo. Los tres corren siempre: cambiar de estilo da un salto de ganancia pero nunca un exceso.
Ganancia de lookahead (como 045–048): gd = min(1, techo/|d|); gm = mínimo de gd en L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en L muestras.
3. Auto Gain: cada 32 muestras, si está activo y la sonoridad a corto plazo de la salida supera −70 LUFS, ajuste += clamp(objetivo − ST, ±6) · 0,3/s · dt, limitado a −12…+24 dB. Apagado mantiene el ajuste.
Link: cada canal hacia la ganancia menor. Delta = u retardada − y. Sonoridad: LoudnessMeter del Core sobre la salida. Continuos suavizados 20 ms en bloques de 32.
