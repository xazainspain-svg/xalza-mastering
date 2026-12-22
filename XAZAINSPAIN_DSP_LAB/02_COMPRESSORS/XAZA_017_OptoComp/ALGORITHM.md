# ALGORITMO — XAZA Opto Comp

1. **Detector.** P ← m + a·(P − m), m = media de s_c² de los canales (s = entrada, opcionalmente con pasa-altos de 2.º orden), a con τ = 5 ms. Nivel = 10·log10(P) (RMS).
2. **Curva.** T = −0,4·PeakReduction dBFS. Compress: R 3, rodilla 18 dB. Limit: R 12, rodilla 8 dB (Core `compressorGainDb`).
3. **Memoria (release dependiente del programa).** Dos seguidores en dB de la ganancia estática G:
   rápido y_f (ataque 10 ms, release 80 ms) y lento y_s (ataque 0,8 s, release 2,5 s). Ganancia = 0,6·y_f + 0,4·y_s.
   Tras compresión sostenida (ambos cargados): g(t)/G = 0,6·e^(−t/0,08) + 0,4·e^(−t/2,5) → 90 % recuperado en 2,5·ln 4 = 3,47 s.
   Tras un pico corto el lento apenas se carga y la vuelta la marca el rápido. En régimen estable ambos valen G: la curva estática es exacta.
4. **Salida.** y = x + Mix·(x·10^(g/20)·Gain − x). Umbral, Gain y Mix con rampas de 20 ms.
