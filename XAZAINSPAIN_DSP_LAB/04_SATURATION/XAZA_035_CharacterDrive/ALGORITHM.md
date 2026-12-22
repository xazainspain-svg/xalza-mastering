# ALGORITHM — XAZA Character Drive

- Por canal: x → ↑N → ADAA1(s(d·u)/d) → ↓N → Low Cut (HP 2.º orden) → High Cut (LP 2.º orden, ≤ 0,45·fs) → Tone (estantería alta 2 kHz). Filtros en off = coeficientes identidad.
- Curvas (s(0) = 0, s'(0) = 1) y antiderivadas A (ADAA usa A(d·u)/d²):
  - Soft: tanh u; A = logCosh u.
  - Hard: u − u³/3 (|u| ≤ 1), ±2/3 fuera; A = u²/2 − u⁴/12, fuera 5/12 + 2/3(|u| − 1).
  - Asym: (tanh(u + 0,4) − tanh 0,4)/sech² 0,4; A = (logCosh(u + 0,4) − tanh 0,4·u)/sech² 0,4.
  - Diode: u ≥ 0 tanh u, u < 0 2·tanh(u/2); A = logCosh u, o 4·logCosh(u/2).
- y = d + mix·(w − d), d = entrada retrasada 63 muestras @48 kHz (Kaiser-sinc fase lineal 64 taps/fase, downShift = retardo ADAA). N = 8 / 4 / 2.
- Parámetros deslizados 20 ms (cada 32 muestras; filtros recalculados mientras se deslizan); Style cambia al instante.
