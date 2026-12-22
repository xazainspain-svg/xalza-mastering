# Algoritmo (XAZA Air Exciter 1.0.0)
`DSP/AirExciterEngine.h`, doble precisión interna, latencia 0.

1. Realce en paralelo: y = x + aM·BP(x) + aH·HP(x), a = 10^(G/20) − 1. BP = pasa-banda RBJ de pico 0 dB (Q 0,7) a Mid Air Freq; HP = pasa-altos de 1.er orden a High Air Freq. Ambos son reales positivos (Re H ≥ 0), por eso la suma nunca baja de 0 dB con ganancias ≥ 0. `responseDb` calcula |1 + aM·BP + aH·HP| (vista y pruebas).
2. Detector: pasa-altos 4 kHz (Q 0,707) de la señal media, media cuadrática con un polo de 3 ms, en dBFS.
3. Retirada r = Smooth · clamp((nivel − Sensitivity)/12 dB, 0, 1). Ganancias aplicadas G·(1 − r), deslizadas en dB: 1 ms al bajar, 60 ms al subir. Con objetivo 0 y residuo < 1e-6 dB se fija a 0.
4. Armónicos: e = HP 3 kHz(x); d = ADAA[tanh(4e + 0,2) − tanh(0,2)]/4 − (e + e[−1])/2 (la parte lineal se cancela; el promedio iguala el medio muestra de retardo del ADAA), pasa-altos 3 kHz otra vez, × Harmonics.
5. Salida = seco + Mix·(procesado − seco), × Output. Con todo a 0, salida = entrada bit a bit.
