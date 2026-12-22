# Algoritmo — XAZA Plate Reverb

- Entrada mono (L+R)/2 → predelay → Low Cut (RBJ 2.º orden) → 6 pasa-todo de difusión (1,61/1,19/4,37/3,07/7,93/11,29 ms, g 0,75–0,6 × Density).
- Tanque en ocho de dos ramas (topología pública): u = entrada difusa + final de la otra rama → pasa-todo modulado (g −0,7; lectura con interpolador pasa-todo y modulación aleatoria suavizada, hasta 0,8 ms) → retardo 1 → filtro de decaimiento de 3 bandas → pasa-todo (g 0,6) → retardo 2. Large: 12,1/85,2/33,5/68,1 ms y 16,7/72,2/42,9/58,7 ms; Small = ×0,62.
- Decaimiento por rama: o = gM·y + (gB − gM)·LP250(y) + (gD − gM)·(y − LP_damp(y)), g = 10^(−3·L/(fs·RT)) con L = longitud total de la rama y RT = Decay, Decay·Bass o Decay·Damping.
- Estéreo: L suma tomas de la rama 2 y resta tomas de la rama 1; R al revés (posiciones propias); Width por M/S; Mix lineal (0 = entrada exacta).
- El gráfico usa rt60At (mismas fórmulas).
