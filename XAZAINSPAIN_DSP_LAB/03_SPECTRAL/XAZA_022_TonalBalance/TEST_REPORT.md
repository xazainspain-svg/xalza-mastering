# TEST REPORT — XAZA Tonal Balance 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK, 26 aserciones
Ruido blanco LCG portable; niveles de salida medidos con una FFT de 65536 puntos independiente del motor. Salida literal:
```
[latency] 44100 Hz: impulse at 2048 (N = 2048), amount 0: max |out - delayed in| 0.00e+00
[latency] 48000 Hz: impulse at 2048 (N = 2048), amount 0: max |out - delayed in| 0.00e+00
[latency] 96000 Hz: impulse at 4096 (N = 4096), amount 0: max |out - delayed in| 0.00e+00
[ontarget] white noise, target +3 dB/oct: largest applied correction 0.27 dB; output vs input 100 Hz-10 kHz max 0.13 dB
[tilt] slope 100 Hz-10 kHz: input +3.01 dB/oct, target 0: amount 100 % +0.11, amount 50 % +1.56 dB/oct
[limits] boost 2 / cut 3: applied range -3.000 .. +2.000 dB
[hold] max curve change: silence 0.0000 dB, hold + darker input 0.0000 dB, released 15.59 dB
[misc] delta vs (processed - delayed dry): max error 1.86e-09
All tests passed (26 assertions in 6 test cases)
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia (impulso) | = N | 2048 / 2048 / 4096 |
| Amount 0 | salida = entrada retrasada | error 0 |
| Señal ya en el objetivo | corrección < 1 dB; salida ±1 dB | 0,27 dB; 0,13 dB |
| Pendiente +3 → objetivo 0 | Amount 100 %: < ±0,5 dB/oct; 50 %: mitad ±0,5 | +0,11; +1,56 dB/oct |
| Límites +2 / −3 dB | dentro y alcanzados | −3,000 … +2,000 dB |
| Gate / Hold | curva quieta < 0,001 dB; al soltar Hold vuelve a aprender | 0,0000 / 0,0000 dB; 15,6 dB |
| Mix 0 / Delta | exacto; delta = procesado − seco | exacto; 1,9e-9 |
| Bloques 1 / 37 / 512 / 4096 | idéntico | OK |
| NaN/inf, mono | finita; mono Amount 0 exacto | OK |

Ajustes de la prueba durante el desarrollo (documentados): los índices de banda de la medida de pendiente estaban mal (640 Hz en vez de 100 Hz) y se corrigieron; la prueba de Gate mide tras 1 s de silencio (las tramas que aún solapan el ruido cuentan) con tolerancia 0,001 dB (resto de la transición de 100 ms).

## Render (Benchmarks/results/tilt_render.csv, Documentation/tilt_render.png)
Ruido blanco 10 s, objetivo −3 dB/oct, niveles relativos a la banda de 1 kHz. 100 Hz / 10,24 kHz: entrada −10,73 / +9,60 dB; por defecto (50 %, +4/−6) −5,29 / +5,70; Amount 100 %, ±12: +4,09 / +1,80 (limitado por ±12 dB; el objetivo pide +9,93 / −10,07).

## Sanitizers
ASan + UBSan (GCC, -O1): 6/6 pruebas, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS** en 4 ejecuciones aisladas. Una ejecución lanzada a la vez que el standalone en el mismo Xvfb terminó con segfault en "Open plugin (cold)" (no reproducido en ejecuciones aisladas; ver K-012 de Precision EQ, mismo patrón).

## CPU (Benchmarks/results/tonal_bench.csv; estéreo, bloques de 256)
1,18 % @44,1, 1,55 % @48, 2,17 % @96, 4,92 % @192 kHz de un núcleo.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
- Calidad perceptiva sobre música real (no hay prueba objetiva aquí).
