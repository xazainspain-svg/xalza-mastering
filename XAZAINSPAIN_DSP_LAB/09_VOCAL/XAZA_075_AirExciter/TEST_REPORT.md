# TEST REPORT — XAZA Air Exciter 1.0.0

Entorno: Linux x64, GCC (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 4/4 OK (13 aserciones)
```
[MEDIDO] mid 6 dB @5 kHz, high 0 dB @10 kHz: 100 Hz +0.01 (+0.01) 1000 Hz +0.89 (+0.89) 3000 Hz +4.54 (+4.54) 5000 Hz +6.00 (+6.00) 8000 Hz +4.56 (+4.56) 12000 Hz +2.28 (+2.28) 16000 Hz +0.91 (+0.91)
[MEDIDO] mid 0 dB @5 kHz, high 8 dB @10 kHz: 100 Hz +0.00 (+0.00) 1000 Hz +0.16 (+0.16) 3000 Hz +1.25 (+1.25) 5000 Hz +2.72 (+2.72) 8000 Hz +4.65 (+4.65) 12000 Hz +6.38 (+6.38) 16000 Hz +7.35 (+7.35)
[MEDIDO] mid 4 dB @5 kHz, high 10 dB @10 kHz: 100 Hz +0.01 (+0.01) 1000 Hz +0.93 (+0.93) 3000 Hz +4.62 (+4.62) 5000 Hz +6.43 (+6.43) 8000 Hz +7.14 (+7.14) 12000 Hz +8.37 (+8.37) 16000 Hz +9.32 (+9.32)
[MEDIDO] worst deviation from the formula 0.0000 dB
[MEDIDO] lowest response 20 Hz .. 22 kHz over boosts 0/6/12 dB: +0.000000 dB
[MEDIDO] 10 kHz at -50 dBFS peak (detector -53.1 dBFS): gain +5.629 dB, predicted +5.629 (reduction 0 %)
[MEDIDO] 10 kHz at -36 dBFS peak (detector -39.1 dBFS): gain +5.629 dB, predicted +5.629 (reduction 0 %)
[MEDIDO] 10 kHz at -30 dBFS peak (detector -33.1 dBFS): gain +5.629 dB, predicted +5.629 (reduction 0 %)
[MEDIDO] 10 kHz at -24 dBFS peak (detector -27.1 dBFS): gain +4.392 dB, predicted +4.397 (reduction 18 %)
[MEDIDO] 10 kHz at -18 dBFS peak (detector -21.1 dBFS): gain +2.114 dB, predicted +2.119 (reduction 56 %)
[MEDIDO] 10 kHz at -12 dBFS peak (detector -15.1 dBFS): gain +1.114 dB, predicted +1.114 (reduction 75 %)
[MEDIDO] 4 kHz at -12 dBFS: 2nd harmonic -200.0 dB re input (harmonics 0), -33.2 (50 %), -27.2 (100 %); 100 vs 50 % = +6.02 dB
[MEDIDO] 200 Hz at -6 dBFS, harmonics 100 %: 2nd harmonic -144.5 dB re input
[MEDIDO] neutral: max difference 0; mix 0: 0; blocks 480 vs 37: 0; full settings + 12 dB output on full-scale noise: peak 12.39, finite 1
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Curva estática vs fórmula (3 ajustes × 7 frecuencias) | < 0,01 dB | 0,0000 dB |
| Sin caída bajo 0 dB (boosts 0/6/12) | ≥ 0 dB | mínimo +0,000000 dB |
| Retirada dinámica vs ley estática (6 niveles) | < 0,1 dB | ≤ 0,005 dB |
| Harmonics 0 / 50 / 100 % | 0: lineal; 100 vs 50: +6,02 ± 0,05 dB | −200 dB; +6,02 dB |
| 200 Hz con Harmonics 100 % | < −60 dB | −144,5 dB |
| Neutro / Mix 0 / bloques 480 vs 37 | exacto | 0 / 0 / 0 |
| Todo al máximo, ruido a fondo de escala, +12 dB | finito | pico 12,39, finito |

## Render (Benchmarks/results/dynamic.csv, Documentation/curves.png)
Por defecto (Mid +3 @5k, High +4 @10k, Sens −30, Smooth 50 %): 10 kHz +3,244 dB hasta −27 dBFS de pico, baja a +1,598 dB desde −12 dBFS (retirada 50 %); medido frente a previsto ≤ 0,002 dB.

## Sanitizers
ASan + UBSan (GCC, -O1): 4/4, sin informes.

## pluginval
Nivel 10, Linux, Xvfb, proceso aparte y `--validate-in-process`: **SUCCESS** en ambos.

## CPU (Benchmarks/results/bench.csv; estéreo, bloques de 256, Harmonics 50 %, nivel cambiando)
0,70 % @44,1, 0,71 % @48, 1,43 % @96, 2,85 % @192 kHz de un núcleo.

## No verificado
- Escucha y prueba en DAW, pendiente del usuario. Tiempos y rango de la retirada: HIPÓTESIS de diseño.
