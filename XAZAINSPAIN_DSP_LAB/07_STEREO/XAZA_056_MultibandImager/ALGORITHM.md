# Algoritmo (XAZA Multiband Imager 1.0.0)
`DSP/MultibandImagerEngine.h`, doble precisión interna, latencia 0.

1. M = (L+R)/2, S = (L−R)/2, divididos por el mismo árbol LR4 de 4 bandas con compensación pasa-todo (`MultibandSplitter`).
2. Por banda: S'_k = Width_k·S_k + Widen_k·D_k(M_k); D_k = 4 pasa-todo de Schroeder en serie (g 0,6; 1,3 / 2,9 / 4,7 / 7,1 ms × Size), uno por banda.
3. M' = Σ M_k (pasa-todo del divisor), S' = Σ S'_k; L = M' + S', R = M' − S'. La suma mono 2M' conserva la magnitud de la entrada en toda frecuencia.
4. Width/Widen suavizados 20 ms; cortes deslizados en escala logarítmica en una rejilla de 32 muestras (independiente del bloque).
5. Medidores: correlación por banda con L_k = M_k + S'_k, R_k = M_k − S'_k (promedios de 300 ms) y global sobre la salida.
