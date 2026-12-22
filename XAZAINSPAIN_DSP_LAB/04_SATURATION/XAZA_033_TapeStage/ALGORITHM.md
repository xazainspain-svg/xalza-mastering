# ALGORITHM — XAZA Tape Stage

- Por canal: x → E (estantería alta RBJ 3 kHz, +E dB) → ↑N → ADAA1(s) → ↓N → E⁻¹ (numerador y denominador intercambiados: inverso exacto, E es de fase mínima) → bump (campana RBJ Q 1) → paso bajo de 2.º orden → inclinación (estantería alta 10 kHz).
- s(u) = (tanh(d·u + a) − tanh a)/(d·sech² a), a = 0,05, d = 10^(Input/20): s(0) = 0, s'(0) = 1. Antiderivada con logCosh.
- Voz (HIPÓTESIS): 15 ips E +6, bump 50 Hz +2 dB, LP 18 kHz; 30 ips E +4, bump 90 Hz +1,2 dB, LP 24 kHz (≤ 0,45·fs). Bias Under: E +2, inclinación +1 dB; Over: E −2, inclinación −1,5 dB.
- y = d + mix·(w − d), d = entrada retrasada la latencia del sobremuestreo (63 @48 kHz, Kaiser-sinc fase lineal 64 taps/fase, downShift = retardo ADAA). N = 8 / 4 / 2.
- Parámetros deslizados 20 ms, cada 32 muestras; Speed/Bias cambian coeficientes al instante.
