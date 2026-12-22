# TEST REPORT — XAZA Spectral Ducker 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK, 26 aserciones
Principal: ruido LCG portable con pendiente (polo 0,6). Niveles medidos con una FFT de 32768 puntos independiente del motor. Salida literal:
```
[latency] 44100 Hz: impulse at 1024 (N = 1024); silent sidechain: max |out - delayed in| 0.00e+00
[latency] 48000 Hz: impulse at 1024 (N = 1024); silent sidechain: max |out - delayed in| 0.00e+00
[latency] 96000 Hz: impulse at 2048 (N = 2048); silent sidechain: max |out - delayed in| 0.00e+00
[duck] sidechain 1 kHz -12 dBFS (amount 50 %, range 12): main 125 Hz +0.00, 500 Hz -0.09, 1 kHz -10.30, 2 kHz -0.00, 8 kHz +0.00 dB; band cut 12.00 dB
[threshold] sc -40 dBFS, thr -30: max cut 0.0000 dB | sc -18: amount 100 % 9.90 dB, 25 % 2.47 dB | range 4: max 3.999 dB
[release] cut at 1 kHz when the sidechain stops 9.00 dB, 1 s later 0.0000 dB
[misc] delta vs (processed - delayed dry): max error 3.73e-09
[misc] mono main + mono sidechain: cut at 1 kHz 9.00 dB
All tests passed (26 assertions in 5 test cases)
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia (impulso) | = N | 1024 / 1024 / 2048 |
| Sidechain silencioso | salida = entrada retrasada | error 0 |
| Sidechain 1 kHz −12 dBFS | 1 kHz < −9 dB; 125 Hz y 8 kHz ±0,3 dB; corte ≤ Range | −10,30; +0,00 / +0,00; 12,00 dB |
| Umbral / Amount / Range | sin corte bajo umbral; 25 % = ¼ del 100 % ±0,5; Range 4 alcanzado y no superado | 0,0000; 2,47 vs 9,90; 3,999 dB |
| Release | corte > 3 dB al parar; < 0,01 dB 1 s después | 9,00; 0,0000 dB |
| Mix 0 / Delta | exacto; delta = procesado − seco | exacto; 3,7e-9 |
| Bloques 1 / 37 / 512 / 4096 | idéntico | OK |
| NaN/inf en principal y sidechain, mono | finita; mono con sidechain mono funciona | OK; 9,00 dB |

## Render (Benchmarks/results/formant_render.csv, Documentation/formant_render.png)
Sidechain con tonos de 500 / 1500 / 3000 Hz a −14 dBFS, ajustes por defecto: corte medido en la principal −8,3 / −8,2 / −7,9 dB en esas bandas (motor: −9,0), −4 a −5 dB en las vecinas, −0,53 dB a 5,1 kHz. Diferencia medida frente al motor ≤ 0,7 dB.

## Sanitizers
ASan + UBSan (GCC, -O1): ver línea final.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz y bus sidechain: **SUCCESS**.

## CPU (Benchmarks/results/duck_bench.csv; principal y sidechain estéreo, bloques de 256)
1,31 % @44,1, 1,61 % @48, 3,44 % @96, 8,15 % @192 kHz de un núcleo.

## No verificado
- Prueba en DAW (enrutado de sidechain en FL Studio / Ableton / REAPER), pendiente del usuario.
