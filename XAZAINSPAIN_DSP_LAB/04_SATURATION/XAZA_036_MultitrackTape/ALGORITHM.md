# ALGORITHM — XAZA Multitrack Tape

- Por canal: x → E (estantería alta RBJ en la frecuencia de giro de la norma, +6 dB) → ↑N → ADAA1(s) → ↓N → E⁻¹ (biquad invertido, inverso exacto) → bump (campana +, Q 1) → valle (campana − a 2× la frecuencia del bump, Q 1,2) → paso bajo de 2.º orden.
- Frecuencia de giro = 1/(2π·τ): 7,5 ips NAB 50 µs / CCIR 70 µs; 15 ips NAB 50 µs / CCIR 35 µs; 30 ips 17,5 µs (ambas). Limitada a 0,4·fs.
- s(u) = (tanh(d·u + a) − tanh a)/(d·sech² a), a = 0,03, d = 10^((Input + Calibración)/20).
- Voz (HIPÓTESIS): 7,5 ips bump 40 Hz +2,5 / valle −1,0 / LP 14 kHz; 15 ips 60 Hz +1,8 / −0,8 / 20 kHz; 30 ips 110 Hz +1,2 / −0,6 / 24 kHz (≤ 0,45·fs).
- y = d + mix·(w − d), d = entrada retrasada 63 muestras @48 kHz. N = 8 / 4 / 2. Input/Mix/Output deslizados 20 ms; Speed/Standard/Calibration al instante.
