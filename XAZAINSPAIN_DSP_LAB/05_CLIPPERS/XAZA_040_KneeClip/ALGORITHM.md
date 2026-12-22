# Algoritmo — XAZA Knee Clip

Por canal:
1. v = E(g·x): g = Input, E = estantería alta RBJ 3 kHz, Q 0,707, ganancia Colour.
2. Sobremuestreo 8x (4x ≥ 80 kHz, 2x ≥ 160 kHz), fase lineal; ADAA de 1.er orden con antiderivada analítica.
3. Curva (techo positivo c₊ = Ceiling, negativo c₋ = c₊(1 − Asym/2), k = Knee/2):
   g(t) = t si t ≤ 1−k; t − (t−(1−k))²/(4k) si 1−k < t < 1+k; 1 si t ≥ 1+k  (C¹: pendiente 1 → 0).
   G(t) = t²/2; t²/2 − (t−(1−k))³/(12k); (1+k)²/2 − 2k²/3 + (t − 1 − k).
   f(u) = c₊ g(u/c₊) (u ≥ 0), −c₋ g(−u/c₋) (u < 0); F(u) = c² G(|u|/c).
4. Decimación y w = E⁻¹(·) (inverso exacto: b ↔ a de la misma estantería de fase mínima).
5. wet = g·x_d + DC(w − g·x_d) (DC 5 Hz solo sobre la parte recortada). Guard On: wet ∈ [−c₊, c₊].
6. y = (x_d + Mix (wet − x_d))·Output. x_d = entrada retrasada la latencia del sobremuestreador (63 @48 kHz).
Parámetros suavizados 20 ms en bloques de 32 muestras.
