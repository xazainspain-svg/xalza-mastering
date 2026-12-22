# TEST REPORT — XAZA Bass Stereo 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK
Salida literal:
```
neutral: worst mid/side magnitude deviation 0.00000 dB (20 Hz .. 15 kHz)
width 0 (f1 80 Hz) at     20 Hz: side   -48.20 dB, mid -0.0000 dB
width 0 (f1 80 Hz) at     27 Hz: side   -37.85 dB, mid -0.0000 dB
width 0 (f1 80 Hz) at     40 Hz: side   -24.61 dB, mid -0.0000 dB
width 0 (f1 80 Hz) at     80 Hz: side    -6.02 dB, mid -0.0000 dB
width 0 (f1 80 Hz) at    320 Hz: side    -0.03 dB, mid -0.0000 dB
width 0 (f1 80 Hz) at   2000 Hz: side    -0.00 dB, mid -0.0000 dB
width 200 % at 25 Hz: side +5.893 dB; width 50 % band at 550 Hz: -5.922 dB; top band 16 kHz: -0.0001 dB
mono at 30 Hz (band 0): correlation +1.0000, side/mid -120.00 dB
anti-phase at 30 Hz (band 0): correlation -1.0000, side/mid -120.00 dB
side -6 dB at 1000 Hz (band 3): correlation +0.6000, side/mid -6.02 dB
block 1: max difference 0
block 37: max difference 0
block 4096: max difference 0
listen side with a mono tone: -200.0 dB
All tests passed (43230 assertions in 5 test cases)

```
| Prueba | Criterio | Resultado |
|---|---|---|
| Todo al 100 % | Mid y Side planos < 0,01 dB (20 Hz–15 kHz) | 0,00000 dB |
| Banda 1 al 0 %, corte 80 Hz | lado ≤ −36 dB a 20 Hz, ≤ −30 a 27, ≤ −20 a 40, −5…−7 a 80, ±0,05 a 320, ±0,01 a 2 kHz; Mid ±0,01 | −48,20 / −37,85 / −24,61 / −6,02 / −0,03 / −0,00; Mid 0,0000 |
| 200 % / 50 % / Above | +6,02 ±0,15; −6,02 ±0,15; 0 ±0,01 | +5,893; −5,922; −0,0001 dB |
| Medidores | mono > 0,999; fase opuesta < −0,999; lado −6 dB: S/M −6,02 ±0,1 y correlación 0,6 ±0,01 | +1,0000; −1,0000; −6,02 y 0,6000 |
| Bloques 1 / 37 / 4096 vs 512 | idéntico | 0 |
| Escucha de lado con tono mono / mono / NaN-inf | < 1e-6; paso exacto; finito | −200 dB; exacto; OK |

## Render (Benchmarks/results/side_response.csv, Documentation/side_response.png)
Respuesta del lado en pasos de 1/6 de octava (16 Hz–20 kHz) para Init, Club Safe y Gradual; Mid de Init entre −0,0001 y +0,0002 dB en toda la banda.

## Sanitizers
ASan + UBSan (GCC, -O1): 5/5, sin informes.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/bst_bench.csv; estéreo, bloques de 256)
0,38 % @44,1, 0,39 % @48, 0,68 % @96, 1,21 % @192 kHz de un núcleo.

## No verificado
- Prueba en DAW, pendiente del usuario. El fundido de Bypass mezcla 20 ms de señal con y sin el pasa-todo del divisor (posible coloración breve, no medida).
