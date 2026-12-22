# Algoritmo — XAZA Band Enhancer

Por canal y banda k (k = 1…5):
1. b_k = BP_k(x), BP_k = dos pasa-banda RBJ idénticos en serie (pico 0 dB, Q = Width). Tasa base.
2. Sobremuestreo 4x (2x si fs ≥ 80 kHz), fase lineal, 64 coeficientes por fase @48 kHz.
3. s_k = ADAA1 de f(d·u)/d (d = drive), con antiderivada analítica:
   - Clean f = u, F = u²/2. Soft f = tanh u, F = ln cosh u.
   - Warm f = (tanh(u+a) − tanh a)/(1 − tanh² a), a = 0,3.
   - Rectify f = u + √(1+u²) − 1, F = u²/2 + (u√(1+u²) + asinh u)/2 − u.
   Todas cumplen f(0) = 0 y f'(0) = 1: el drive no cambia el nivel en pequeña señal.
4. r = Σ_k (G_k − 1)·s_k en la tasa alta (lineal) → una sola decimación.
5. y = (delay(x) + mix·r)·out. Con todos los G_k = 1 o mix 0 la salida es la entrada retrasada exacta.

Pequeña señal: H(f) = 1 + Σ_k (G_k − 1)·BP_k(f)² (suma compleja; la usa la pantalla).
Latencia = latencia del sobremuestreador (63 @44,1/48 kHz, 31 @96 kHz, 63 @192 kHz).
Parámetros suavizados 20 ms por bloques de 32 muestras; filtros recalculados solo al moverse freq/width.
