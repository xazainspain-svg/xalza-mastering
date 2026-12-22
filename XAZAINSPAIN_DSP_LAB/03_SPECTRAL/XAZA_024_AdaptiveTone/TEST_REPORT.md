# TEST REPORT — XAZA Adaptive Tone 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK
Salida literal:
```
neutral case 0: max error 0
neutral case 1: max error 0
static     40 Hz: measured +5.920 dB, displayed +5.920 dB
static    120 Hz: measured +2.989 dB, displayed +2.989 dB
static    400 Hz: measured -0.069 dB, displayed -0.069 dB
static   1000 Hz: measured -0.777 dB, displayed -0.777 dB
static   2500 Hz: measured -2.991 dB, displayed -2.991 dB
static   6000 Hz: measured -0.463 dB, displayed -0.463 dB
static  10000 Hz: measured +1.776 dB, displayed +1.776 dB
static  16000 Hz: measured +3.803 dB, displayed +3.803 dB
level -10 dBFS: body gain 0.000 dB, 50 Hz +0.000 dB, 16 kHz +0.000 dB (expected gain 0.0)
level -18 dBFS: body gain 0.001 dB, 50 Hz +0.001 dB, 16 kHz +0.001 dB (expected gain 0.0)
level -28 dBFS: body gain 3.000 dB, 50 Hz +2.911 dB, 16 kHz +2.887 dB (expected gain 3.0)
level -38 dBFS: body gain 6.000 dB, 50 Hz +5.811 dB, 16 kHz +5.761 dB (expected gain 6.0)
level -48 dBFS: body gain 8.999 dB, 50 Hz +8.690 dB, 16 kHz +8.609 dB (expected gain 9.0)
level -60 dBFS: body gain 9.000 dB, 50 Hz +8.692 dB, 16 kHz +8.611 dB (expected gain 9.0)
pink  noise, comp off: level change +2.92 dB (comp gain +0.00 dB)
white noise, comp off: level change +4.13 dB (comp gain +0.00 dB)
pink  noise, comp on : level change -0.00 dB (comp gain -2.93 dB)
white noise, comp on : level change +1.20 dB (comp gain -2.93 dB)
block 1: max difference 0
block 37: max difference 0
block 4096: max difference 0
delta error 7.45e-09
All tests passed (115225 assertions in 5 test cases)

```
| Prueba | Criterio | Resultado |
|---|---|---|
| Neutro (Amount 0; ganancias 0) | salida = entrada | error 0 / 0 |
| Estático, curva aplicada vs mostrada (8 frecuencias) | < 0,01 dB | coincide a 0,001 dB en todas |
| Adapt 100 %, ref −18 dBFS, Body/Air +6 | 0 a ≥ ref; 3 a −28; 6 a −38; 9 a −48 y −60 (±0,05) | 0,000 / 0,001 / 3,000 / 6,000 / 8,999 / 9,000 |
| Level Comp, Body/Air +6 | ruido rosa < 0,1 dB y menor que sin compensar | −0,00 dB (sin: +2,92); blanco +1,20 (sin: +4,13) |
| Bloques 1 / 37 / 4096 vs 512 | idéntico | 0 |
| Mix 0 / Delta / mono / NaN-inf | exacto; delta = procesado − seco; finito | exacto; 7,45e-9; OK |

## Render (Benchmarks/results/level_render.csv, Documentation/level_render.png)
Ajustes por defecto (Adapt 50 %, referencia −18): ganancia a 50 Hz +0,86 dB de 0 a −15 dBFS, +1,34 a −30, +1,98 a −50 dBFS y menos (tope); medido en la salida igual a la curva informada (≤ 0,001 dB). 1 kHz solo recibe la compensación de nivel (−0,59 a −1,65 dB).

## Sanitizers
ASan + UBSan (GCC, -O1): 5/5, sin informes.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/atone_bench.csv; estéreo, bloques de 256, nivel cambiando)
1,73 % @44,1, 1,94 % @48, 3,78 % @96, 7,50 % @192 kHz de un núcleo.

## No verificado
- Escucha y prueba en DAW, pendiente del usuario. La escala de profundidad (20 dB) es HIPÓTESIS, no un resultado.
