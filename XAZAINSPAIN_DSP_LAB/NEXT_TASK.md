# Next task

**021 — Supresor de resonancias** (03_SPECTRAL), plugin independiente.

Base: `01_EQUALIZERS/XAZA_001_PrecisionEQ/DSP/ResonanceSuppressor.h` (STFT, ~20 ms) y `xaza::dsp::detectResonances`.
Scope v1.0 (propuesta): profundidad, nitidez, selectividad, velocidad (ataque/release), rango de frecuencias, modo suave/duro, M/S, delta, mix; latencia fija informada al host.
Tests: señal sin resonancias casi intacta; resonancia sintética reducida X dB medidos; reconstrucción con profundidad 0; independencia de bloque; latencia exacta.

Abierto: pruebas en DAW (K-001); fase lineal 001 (K-008); latencia 045 (K-013); THD 011 pico (K-015); CPU 8x de 031 (K-016).
