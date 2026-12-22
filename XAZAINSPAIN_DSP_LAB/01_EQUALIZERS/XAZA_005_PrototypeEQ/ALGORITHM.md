# ALGORITHM — XAZA Prototype EQ

- Prototipos analógicos de paso bajo normalizados (corte en 1), como pares de polos (ω, Q) y un polo real opcional:
  - Butterworth: polos en el círculo unidad, Q_k = −1 / (2·cos((2k+n−1)·π / 2n)).
  - Chebyshev I (0,5 dB): ε = √(10^(0,05) − 1), v = asinh(1/ε)/n, σ_k = −sinh v·sin θ_k, Ω_k = cosh v·cos θ_k; órdenes pares con ganancia 1/√(1+ε²) (banda pasante entre −0,5 y 0 dB); borde del rizado = f.
  - Bessel: raíces del polinomio de Bessel inverso (Durand-Kerner, 500 iteraciones), escaladas por bisección para que |H(j1)| = −3,01 dB. Tabla calculada una vez (en prepare).
  - Linkwitz-Riley de orden n: Butterworth n/2 al cuadrado (dos polos reales = sección con Q 0,5).
- Paso alto: s → 1/s (cada sección va a f/ω_k con el mismo Q). Paso bajo: sección a f·ω_k. Frecuencias de sección limitadas a 0,495·fs.
- Cada sección: biquad de magnitud ajustada (Core `MatchedFilter`, M. Vicanek), salvo Linkwitz-Riley, que usa biquads bilineales con prewarp en f para que LP y HP sean exactamente complementarios.
- Campana: ajustada; corte = inversa exacta del realce. Estantería 1.er orden: H = (s + √G)/(s + 1/√G) (grave) y su simétrica (aguda). Notch y All Pass: bilineales (cero exacto en f, |H| = 1). Tilt: Core `tilt1`.
- Rutas en orden de banda: la señal se pasa de L/R a M/S (M = (L+R)/2, S = (L−R)/2) solo cuando cambia la ruta; las bandas Stereo se quedan en el dominio actual; al final vuelve a L/R.
- Frecuencia, Q, ganancia y salida se suavizan 20 ms; coeficientes cada 32 muestras mientras algo cambia. Latencia 0.
