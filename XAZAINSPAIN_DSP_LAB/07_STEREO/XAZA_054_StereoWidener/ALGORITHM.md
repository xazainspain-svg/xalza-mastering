# Algoritmo (XAZA Stereo Widener 1.0.0)
`DSP/StereoWidenerEngine.h`, doble precisión interna, latencia 0.

1. M = (L+R)/2, S = (L−R)/2.
2. Banda: HP de 4.º orden (dos Butterworth de 2.º orden) en Low Cut y LP de 2.º orden en High Cut sobre M.
3. Decorrelación D: Haas = retardo fraccional (interpolación lineal, suavizado 50 ms) de 3–30 ms; Diffuse = 4 pasa-todo de Schroeder en serie (g 0,6; 1,3 / 2,9 / 4,7 / 7,1 ms × Size), magnitud plana. Ambos caminos corren siempre; el modo se mezcla con un fundido de 20 ms.
4. S' = Width·S + Amount·D(banda(M)); L = M + S', R = M − S'. Por tanto L + R = 2M siempre.
5. Amount 0 y Width 100 %: no se recalcula L/R (paso bit a bit).
6. Correlación = E[LR]/√(E[L²]E[R²]) con promedios de 300 ms; vectorscopio con una de cada 4 muestras.
