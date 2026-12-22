# Algoritmo (XAZA Loudness Analyzer 1.0.0)
`DSP/LoudnessAnalyzerEngine.h` envuelve dos componentes del Core:
- `LoudnessMeter`: ponderación K (estantería + paso alto de BS.1770 derivados del prototipo analógico para cualquier frecuencia de muestreo), bloques de 100 ms; M = media de 4 bloques, S = media de 30; integrado con compuerta absoluta −70 LUFS y relativa −10 LU sobre bloques de 400 ms con 75 % de solape; LRA (Tech 3342): valores S cada 100 ms, compuerta −70 y −20 LU, percentil 95 − percentil 10. Integrado y LRA usan histogramas de 0,01 LU (sin asignación, duración ilimitada, error de cuantización ≤ 0,005 LU).
- `TruePeakDetector`: interpolador Kaiser-sinc polifásico (32 tomas/fase) con factor tal que la tasa sobremuestreada sea ≥ 192 kHz (BS.1770 anexo 2 pide ≥ 4x a 48 kHz).
- Muestras no finitas se miden como 0 (no envenenan el integrado). Reset/pausa: petición atómica atendida al inicio del siguiente bloque. Historial: anillo lock-free de 6000 puntos (100 ms).
- Ganancia sugerida = min(objetivo − integrado, techo TP − true peak máx.): lo que se puede subir o bajar sin limitador.
