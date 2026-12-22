# TEST REPORT — XAZA Multiband Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 9/9 OK, 26 aserciones
Salida literal:
```
[neutral] 2 bands: |out - splitter sum| max 0.00e+00; magnitude deviation max 0.0000 dB (40 Hz..15 kHz)
[neutral] 3 bands: |out - splitter sum| max 0.00e+00; magnitude deviation max 0.0000 dB (40 Hz..15 kHz)
[neutral] 4 bands: |out - splitter sum| max 0.00e+00; magnitude deviation max 0.0000 dB (40 Hz..15 kHz)
[curve] in -40 dB -> out -40.000 dB (static -40.000)
[curve] in -30 dB -> out -30.000 dB (static -30.000)
[curve] in -24 dB -> out -24.021 dB (static -24.000)
[curve] in -18 dB -> out -22.426 dB (static -22.500)
[curve] in -12 dB -> out -20.900 dB (static -21.000)
[curve] in -6 dB -> out -19.389 dB (static -19.500)
[isolation] band 3 at -60 dB / 20:1: 60 Hz tone -0.0000 dB, 10 kHz tone -42.90 dB
[solo] band 2 solo: 40 Hz -46.0 dB, 700 Hz -0.145 dB (LR4 band-pass theory -0.148)
[mix] delta vs (compressed - dry), makeup ignored: max error 4.56e-08
[ms] side tone change: stereo-linked -12.39 dB, M/S -0.000 dB
[automation] peak before 0.534, after change 0.364
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Sin compresión, 2/3/4 bandas | = suma del divisor (< 1e-6); módulo ±0,01 dB | 0; 0,0000 dB |
| Curva estática (umbral −24, 4:1, pico, cruces 100 Hz/10 kHz) | ±0,3 dB | peor 0,11 dB |
| Aislamiento (banda 3 a −60/20:1) | tono banda 1 ±0,05 dB; tono banda 3 < −30 dB | 0,0000 / −42,90 dB |
| Solo banda 2 | 40 Hz < −35 dB; 700 Hz = teoría LR4 ±0,02 dB | −46,0; −0,145 (teoría −0,148) |
| Mix 0 / Delta | = seco; ratio 1 → delta 0; delta = comp − seco | OK; error 4,6e-8 |
| Modo M/S | Side bajo sin cambio ±0,05 dB | −0,000 dB (estéreo enlazado: −12,39) |
| Bloques 1 / 37 / 512 / 4096 | idéntico | OK |
| Automatización (cruces, umbral, makeup +12, solo) | finita; pico < 4× | 0,364 frente a 0,534 |
| NaN/inf, mono | finita; mono ±0,02 dB | OK |

Nota: con un tono cerca de un cruce, parte de su energía cae en la banda vecina (filtros LR4); por eso la curva se mide con el tono lejos de los cruces. Es el comportamiento esperado de cualquier divisor de bandas.

## Curvas estáticas (Benchmarks/results/static_curves.csv)
Umbral −24 dB, rodillas 0 y 12 dB, ratios 1,5/2/4/10: diferencia máxima entre medida y curva teórica 0,05 / 0,08 / 0,12 / 0,15 dB (el detector de pico con ataque 1 ms no alcanza del todo cada cresta).

## Sanitizers
ASan + UBSan (GCC, -O1): 9/9 pruebas, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256)
48 kHz: 0,71 % (2 bandas), 1,25 % (3), 1,80 % (4) de un núcleo; 192 kHz con 4 bandas: 6,66 %.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
