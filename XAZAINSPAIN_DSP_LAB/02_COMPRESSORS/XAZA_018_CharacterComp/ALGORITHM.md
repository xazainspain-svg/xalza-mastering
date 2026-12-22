# ALGORITMO — XAZA Character Comp

1. **Entrada.** x_d = x · Input (rampa 20 ms).
2. **Detector.** s = x_d, o bien HP (pasa-altos 2.º orden 100 Hz) o Band (campana +6 dB, 6,5 kHz, Q 0,7) sobre x_d. Ambos filtros corren siempre (sin saltos al cambiar). Nivel = 20·log10(max(|s_L|, |s_R|)).
3. **Curva.** T = −18 dBFS. R ∈ {1, 2, 3, 4, 6, 10, 20, ∞}; rodilla 8 dB (R ≤ 6), 4 dB (10, 20), 0 (Nuke). 1:1 = sin compresión.
4. **Balística (dB).** y ← G + a·(y − G), τ = ataque si G < y, si no release.
5. **Armónicos.** Camino limpio: c = x_d·10^(y/20) retrasado 47 muestras. Camino de color: c sobremuestreado 4x (48 coeficientes por fase, corte 0,95), y = (tanh(k(v + b)) − tanh(kb)) / (k·sech²(kb)), k = 1,6, b = 0,15 (2nd) o 0 (3rd), con ADAA de 1.er orden; diezmado. La distorsión añadida (color − limpio) pasa por un bloqueador de DC de 5 Hz. Un cambio de modo baja el color en 20 ms, cambia la curva y lo vuelve a subir.
6. **Salida.** o = d + Mix·(w·Output − d), d = entrada retrasada 47 muestras. Proceso en trozos de 32 muestras: independiente del bloque del host.
