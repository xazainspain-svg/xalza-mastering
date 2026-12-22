# Algoritmo (XAZA Bass Stereo 1.0.0)
`DSP/BassStereoEngine.h`, doble precisión interna, latencia 0.

1. M = (L+R)/2, S = (L−R)/2.
2. M y S pasan por el mismo árbol LR4 de 4 bandas con compensación pasa-todo (`MultibandSplitter` del Core): M_k y S_k comparten la misma respuesta de fase y Σ bandas = pasa-todo (magnitud plana).
3. S_out = Σ W_k·S_k; M_out = Σ M_k. L = M_out + S_out, R = M_out − S_out. W_k suavizado 20 ms por muestra.
4. Cortes: ordenados (≥ 1/3 de octava entre ellos), se deslizan en escala logarítmica con un polo de 20 ms en una rejilla fija de 32 muestras (sin reinicio de estado, independiente del bloque).
5. Medidores por banda (promedios de potencia de 300 ms de las bandas de salida): correlación = (E[M²] − E[S²]) / (E[M²] + E[S²]) (= E[L·R] normalizado), lado/centro = 10·log10(E[S²]/E[M²]).
6. Mono: la señal pasa sin cambios (solo Output).
