# Algoritmo — XAZA Band Maximizer

Por canal, u = Input·x:
1. División en 6 bandas con cruces LR4 en 120 / 400 / 1200 / 3500 / 9000 Hz (MultibandSplitter del Core; la suma es un pasa-todo de u).
2. Banda k: ganancia de lookahead g_k (Lb = 2 ms) que mantiene |banda_k| ≤ techo. Ganancia aplicada 1 + Spectral·(g_k − 1). Release de la banda = Release × (1000 Hz / centro_k)^(Adaptive/2), limitado a 0,33…4 (centros 60, 220, 700, 2050, 5600, 14000 Hz).
3. w = suma de las bandas retardadas Lb con su ganancia.
4. Final: ganancia de lookahead g_f (Lf = 1,5 ms, release = Release) que mantiene |w| ≤ techo; y = w retardada Lf × g_f.
Ganancia de lookahead (como 045–047): gd = min(1, umbral/|d|); gm = mínimo de gd en L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en L muestras ⇒ |y| ≤ techo exacto.
Link: cada canal hacia la ganancia menor, por banda y en la etapa final. Delta = suma de bandas sin ganancia, retardada − y. Sonoridad: LoudnessMeter del Core sobre la salida. Continuos suavizados 20 ms en bloques de 32.
