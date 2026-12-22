# ALGORITHM — XAZA Iron Stage

- Por canal: x → E (estantería baja RBJ en fc, +E dB) → ↑N → ADAA1(s) → ↓N → E⁻¹ (biquad invertido: inverso exacto, E de fase mínima) → paso bajo de 2.º orden (ancho de banda).
- s(u) = (tanh(d·u + a) − tanh a)/(d·sech² a), d = 10^(Drive/20), a = asimetría del núcleo: s(0) = 0, s'(0) = 1. Antiderivada con logCosh.
- Voz (HIPÓTESIS): Nickel E +6 dB @120 Hz, a 0,02; Steel E +10 dB @180 Hz, a 0,08. Wide LP 40 kHz (≤ 0,45·fs) Q 0,707; Classic 24 kHz Q 0,9; Vintage 16 kHz Q 1,1.
- y = d + mix·(w − d), d = entrada retrasada 63 muestras @48 kHz (Kaiser-sinc fase lineal 64 taps/fase, downShift = retardo ADAA). N = 8 / 4 / 2.
- Drive, Mix y Output deslizados 20 ms (cada 32 muestras); Core/Bandwidth cambian coeficientes al instante.
