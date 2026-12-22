# ALGORITMO — XAZA Master Comp

1. **Detector de pico (por canal).** e ← max(|x|, a_pk·e), a_pk = exp(−1/(τ_pk·fs)). L_pk = 20·log10(e).
2. **Detector RMS (por canal).** P ← x² + a_w·(P − x²), ventana 10 ms; L_now = 10·log10(P). Si L_now ≥ L_rms, L_rms = L_now; si no, L_rms baja hacia L_now con τ = RMS Release (en dB).
3. **Nivel.** L = max(L_rms, L_pk − Crest).
4. **Enlace estéreo.** L_c' = L_c + s·(max(L_L, L_R) − L_c), s = Stereo Link.
5. **Curva.** G = compressorGainDb(L', T, R, K) del Core (rodilla cuadrática de ancho K).
6. **Ataque.** y ← G + a_att·(y − G) si G < y; si no, y = G (los releases están en los detectores).
7. **Salida.** o = x + Mix·(x·10^(y/20)·Output − x). Threshold, Output y Mix con rampa de 20 ms. Latencia 0; el resultado no depende del tamaño de bloque.
