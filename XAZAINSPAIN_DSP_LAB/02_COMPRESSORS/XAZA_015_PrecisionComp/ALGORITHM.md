# ALGORITMO — XAZA Precision Comp

1. **Latencia.** L = round(10 ms·fs). Audio retrasado L; detector retrasado L − round(Lookahead·fs).
2. **Sidechain.** s = x → HPF (biquad, Q 0,707) si ≥ 20 Hz → LPF (biquad, Q 0,707) si ≥ 200 Hz. La escucha usa s retrasado L.
3. **Detector por estilo.** Pico: L = 20·log10|s|. RMS: P ← s² + a_w·(P − s²), L = 10·log10(P), ventana 3 / 10 / 25 ms según estilo.
4. **Enlace.** L_c' = L_c + link·(max(L_L, L_R) − L_c).
5. **Curva.** G = max(compressorGainDb(L', T, R, K), −Range).
6. **Suavizado (dB).** Un polo: ataque si G < y, si no release; en Bus / Opto el release usa τ = Release·(1 + |y|/12) o (1 + |y|/6). Dos etapas (Vocal, Bass, Punch): dos polos en serie con τ/2 cada uno.
7. **Salida.** o = d + Mix·(d·10^(y/20)·Output·AutoGain − d), d = entrada retrasada L; AutoGain = 10^(−0,5·G(0 dBFS)/20) si está activo. La escucha funde (20 ms) hacia el sidechain filtrado.
