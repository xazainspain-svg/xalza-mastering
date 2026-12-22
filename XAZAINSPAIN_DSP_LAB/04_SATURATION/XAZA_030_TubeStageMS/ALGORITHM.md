# ALGORITHM — XAZA Tube Stage MS

- Rutas: Stereo (L, R) o Mid/Side (M = (L+R)/2, S = (L−R)/2; L = M+S, R = M−S).
- Triodo: t(x) = (tanh(dT·x + b) − tanh b) / (dT · sech² b), b = 0,6·Bias, dT = 10^(Triode/20). t(0) = 0 y t'(0) = 1 (ganancia de pequeña señal 1).
- Pentodo: p(x) = tanh(dP·x) / dP, impar.
- Cadena por ruta: ↑N → ADAA1(t) → ADAA1(p) → ↓N. Antiderivadas analíticas con logCosh. N = 8 (≤ 48 kHz), 4 (88,2/96), 2 (≥ 176,4): frecuencia interna ≥ 352,8 kHz. Filtro polifásico Kaiser-sinc de fase lineal (Core), 64 taps por fase a 44,1/48 kHz, compensando el retardo de ADAA (downShift); latencia = taps − 1 = 63 @48 kHz.
- Residuo = DCblock(wet − dry retrasado) × Mix de la ruta; salida = dry + residuo. Mix 0 = copia exacta retrasada.
- Parámetros deslizados 20 ms, actualizados cada 32 muestras.
