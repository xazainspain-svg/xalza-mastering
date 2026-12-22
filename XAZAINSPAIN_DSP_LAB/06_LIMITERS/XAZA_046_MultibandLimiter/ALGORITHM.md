# Algoritmo — XAZA Multiband Limiter

Por canal (L = 2 ms en muestras, 96 @48 kHz):
1. u = Input·x → reparto LR4 en 4 bandas con compensación pasa-todo (Core MultibandSplitter): Σ bandas = pasa-todo(u).
2. Banda k: ganancia de lookahead g_k que mantiene |banda_k| ≤ umbral_k (release_k); banda retardada L × g_k.
3. Suma → ganancia de lookahead g que mantiene |suma| ≤ techo (release final); suma retardada L × g.
Ganancia de lookahead (misma construcción que 045, sin release adaptativo):
gd = min(1, umbral/|d|); gm = mínimo de gd en las últimas L+1 muestras; gr = min(gm, 1 + aR(gr[n−1] − 1)); g = media de gr en las últimas L muestras. Cada término de la media es ≤ gd de la muestra que sale del retardo, así que |d retardada|·g ≤ umbral (pico de muestra, exacto).
Link: cada canal se mueve hacia la ganancia menor (link·(min − g)), lo que mantiene ambos por debajo de su requisito.
Latencia 2L. Continuos suavizados 20 ms en bloques de 32; los cruces se mueven sin reiniciar filtros.
