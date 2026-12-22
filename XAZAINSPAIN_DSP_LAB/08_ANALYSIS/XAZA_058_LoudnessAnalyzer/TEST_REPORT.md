# TEST REPORT — XAZA Loudness Analyzer 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 9/9 OK, 81 aserciones
Salida literal de las pruebas:
```
[3341 #1] 44100 Hz: M -22.991 S -22.991 I -22.990
[3341 #2] 44100 Hz: M -32.991 S -32.991 I -32.990
[3341 #3] 44100 Hz: I -23.011
[3341 #4] 44100 Hz: I -23.011
[3341 #5] 44100 Hz: I -22.975
[3341 #1] 48000 Hz: M -22.993 S -22.993 I -22.990
[3341 #2] 48000 Hz: M -32.993 S -32.993 I -32.990
[3341 #3] 48000 Hz: I -23.011
[3341 #4] 48000 Hz: I -23.011
[3341 #5] 48000 Hz: I -22.975
[3341 #1] 96000 Hz: M -23.011 S -23.011 I -23.010
[3341 #2] 96000 Hz: M -33.011 S -33.011 I -33.010
[3341 #3] 96000 Hz: I -23.031
[3341 #4] 96000 Hz: I -23.031
[3341 #5] 96000 Hz: I -22.995
[3341 #9] 44100 Hz: S min -22.984 max -22.984
[3341 #12] 44100 Hz: M min -22.958 max -22.958
[3341 #9] 48000 Hz: S min -22.986 max -22.986
[3341 #12] 48000 Hz: M min -22.961 max -22.960
[3342 #1] LRA 10.000 (expected 10 +-1)
[3342 #2] LRA 5.000 (expected 5 +-1)
[3342 #3] LRA 20.000 (expected 20 +-1)
[3342 #4] LRA 15.000 (expected 15 +-1)
[true peak] fs/4 phase 0.0: -6.000 dBTP (sample peak -6.00 dBFS, expected -6.0 +0.2/-0.4)
[true peak] fs/4 phase 45.0: -6.000 dBTP (sample peak -9.01 dBFS, expected -6.0 +0.2/-0.4)
[true peak] fs/6 phase 60.0: -6.000 dBTP (sample peak -7.25 dBFS, expected -6.0 +0.2/-0.4)
[true peak] fs/8 phase 67.5: -6.000 dBTP (sample peak -6.69 dBFS, expected -6.0 +0.2/-0.4)
[true peak] fs/4 phase 45.0: 0.000 dBTP (sample peak -3.01 dBFS, expected 0.0 +0.2/-0.4)
[true peak] fs/6 phase 60.0: 0.000 dBTP (sample peak -1.25 dBFS, expected 0.0 +0.2/-0.4)
[true peak] fs/8 phase 67.5: 0.000 dBTP (sample peak -0.69 dBFS, expected 0.0 +0.2/-0.4)
[reset] after reset: I -29.990 (expected -30), 5.00 s measured
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Tech 3341 #1–#5 | ±0,1 LU | peor 0,031 LU (96 kHz) |
| Tech 3341 #9 / #12 | S / M dentro de −23 ±0,1 | −22,984…−22,986 / −22,958…−22,961 |
| Tech 3342 #1–#4 | LRA ±1 LU | error 0,000 LU |
| True peak #15–#18 y 0 dBTP | +0,2 / −0,4 dB | error 0,000 dB |
| Paso de señal | salida = entrada bit a bit | OK |
| Bloques 1 / 37 / 512 / 4096 | lecturas idénticas | OK |
| Reset / pausa / historial | I tras reset = −30 ±0,1; 10 puntos/s; pausa no mide | −29,990; 50 puntos en 5 s; OK |
| NaN / inf | integrado intacto | OK |
| Ganancia sugerida | casos límite TP / objetivo / bajar / sin medida | OK |

## Sanitizers
ASan + UBSan (GCC, -O1): 9/9 pruebas, 81 aserciones, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256)
0,60 % @44,1 kHz (TP 8x), 0,45 % @48 kHz (4x), 0,73 % @96 kHz (2x), 0,84 % @192 kHz (1x) de un núcleo.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
- Comparación con medidores comerciales (no disponibles); la conformidad se basa en las señales EBU sintetizadas.
