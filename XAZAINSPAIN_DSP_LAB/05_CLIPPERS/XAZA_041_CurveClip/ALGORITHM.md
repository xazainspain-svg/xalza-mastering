# Algoritmo — XAZA Curve Clip

Por canal: v = Input·x → sobremuestreo (factor según Quality y fs) → ADAA1 de c·s(u/c) (c = Ceiling) → decimación → retardo de relleno hasta la latencia común → w.
- Normal: y = w·Output·(Gain Match ? 1/Input : 1). Delta: y = (w − Input·x_d)·(mismo factor), x_d = entrada alineada.
- Curvas (s(0) = 0, s'(0) = 1, |s| ≤ 1) y antiderivadas S:
  Hard clamp(t), S = t²/2 | |t| − ½. Cubic t − 4t³/27 (|t| ≤ 1,5), S = t²/2 − t⁴/27 | 0,9375 + |t| − 1,5.
  Tanh tanh t, S = ln cosh t. Algebraic t/√(1+t²), S = √(1+t²) − 1.
- Calidad: 4/8/16x (fs < 80 kHz), 2/4/8x (< 160 kHz), 2/2/4x (resto); 64 coeficientes por fase @48 kHz. Los tres caminos existen; solo se procesa el elegido y al cambiar se reinicia su estado.
Parámetros continuos suavizados 20 ms en bloques de 32 muestras.
