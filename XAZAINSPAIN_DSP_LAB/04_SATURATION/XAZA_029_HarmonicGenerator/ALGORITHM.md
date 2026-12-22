# ALGORITHM — XAZA Harmonic Generator

- u = clamp(drive · focus(x), ±1); focus = paso alto / paso bajo de 2.º orden (solo si se alejan de 20 Hz / 20 kHz).
- g(u) = c2 u² − c3 u³ + c4 u⁴ − c5 u⁵, sin término lineal. Para u = cos θ: uⁿ tiene armónico superior 1/2ⁿ⁻¹, así c_n = 2ⁿ⁻¹ · t_n · F, con t_n el nivel ajustado (lineal) y F = 1/(1 + 3 t3 + 10 t5) el cambio de la fundamental por los términos impares (niveles relativos a la fundamental de salida). predictHarmonicsDb() da el total exacto (u⁴ suma al 2.º, u⁵ al 3.º).
- y = retardo(x) + mix · DCblock(↓4(g(↑4(u)))) / drive. Sobremuestreo polifásico Kaiser-sinc de fase lineal (Core), 64 taps por fase a 44,1/48 kHz; latencia = taps − 1 = 63. Polinomio de grado 5 a 4x: sin alias por debajo de Nyquist.
- Route M/S: el generador trabaja sobre M o S y se reconstruye L/R. Valores deslizados 20 ms, coeficientes cada 32 muestras.
