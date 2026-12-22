# ALGORITMO — XAZA FET Comp

1. **Entrada.** x_d = x · Input (rampa 20 ms).
2. **Detector.** L = 20·log10(max(|x_d,L|, |x_d,R|)) (enlace total, pico).
3. **Curva.** T = −20 dBFS. Ratios R ∈ {4, 8, 12, 20}: G(L) = compresor de rodilla suave 6 dB (Core `compressorGainDb`).
   All: G(L) = compresor(T, R 20, rodilla 12 dB) − 0,2·softRelu(L − T, 12 dB), con softRelu(d, w) = 0 si d ≤ −w/2, d si d ≥ w/2 y (d + w/2)²/(2w) en medio. Pendiente final 1/20 − 0,2 = −0,15.
4. **Balística (dB).** y ← G + a·(y − G), a = exp(−1/(τ·fs)), τ = ataque si G < y, si no release.
5. **Compresión.** c = x_d · 10^(y/20).
6. **Color.** Camino A: c retrasado 47 muestras. Camino B: c sobremuestreado 4x (Kaiser-sinc, 48 coeficientes por fase, corte 0,95 Nyquist), y = tanh(k·v)/k con ADAA de 1.er orden (k = 10^((−12 + 0,24·Color)/20)), diezmado con el retardo del ADAA compensado. Color 0 → A; Color > 0 → B; el cambio se funde en 20 ms. Mismo retardo en ambos.
7. **Salida.** o = d + Mix·(w·Output − d), d = entrada retrasada 47 muestras.
8. Proceso interno en trozos de 32 muestras: la salida no depende del tamaño de bloque del host.
