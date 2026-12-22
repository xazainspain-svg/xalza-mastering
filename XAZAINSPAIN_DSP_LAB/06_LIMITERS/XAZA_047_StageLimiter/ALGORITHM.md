# Algoritmo — XAZA Stage Limiter

Por canal, u = Input·x:
1. Etapa lenta: ganancia de lookahead g1 (L1 = 3 ms) que mantiene |u| ≤ techo·Headroom, con Slow Release; v = u retardada L1 × g1.
2. Etapa rápida: ganancia de lookahead g2 (L2 = 1,5 ms) que mantiene |v| ≤ techo, con Fast Release × (1 + 4·Auto·(1 − g1)); y = v retardada L2 × g2.
Ganancia de lookahead (como 045/046): gd = min(1, umbral/|d|); gm = mínimo de gd en L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en L muestras. Cada término ≤ gd de la muestra que sale del retardo, así que |y| ≤ techo de forma exacta.
Link por etapa (cada canal hacia la ganancia menor). Delta = u retardada (L1 + L2) − y. Sonoridad: LoudnessMeter del Core (BS.1770) sobre la salida. Continuos suavizados 20 ms en bloques de 32.
