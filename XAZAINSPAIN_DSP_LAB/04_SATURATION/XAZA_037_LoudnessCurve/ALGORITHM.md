# ALGORITHM — XAZA Loudness Curve

- Por canal: x·Input → ↑N → ADAA1(f) → ↓N → (Clip On: limitar a ±1) → ·Output.
- g3(x) = (3x − x³)/2, g5(x) = (15x − 10x³ + 3x⁵)/8 en |x| ≤ 1; ±1 fuera. g = (1 − c)·g3 + c·g5. Ambas valen ±1 con pendiente 0 en ±1 (g5 también con 2.ª derivada 0).
- f(x) = x + e·(g(x) − x). Antiderivada: x²/2 + e·(G(x) − x²/2), G3 = (1,5x² − 0,25x⁴)/2, G5 = (7,5x² − 2,5x⁴ + 0,5x⁶)/8, fuera de ±1: G(1) + |x| − 1.
- Ganancia de pequeña señal f'(0) = 1 + e·(0,5 + 0,375·c).
- Neutro (Effect 0 e Input 0 dB): se emite la entrada retrasada 63 muestras @48 kHz, bit a bit. N = 8 / 4 / 2, Kaiser-sinc fase lineal con downShift = retardo ADAA.
- Parámetros deslizados 20 ms (cada 32 muestras).
