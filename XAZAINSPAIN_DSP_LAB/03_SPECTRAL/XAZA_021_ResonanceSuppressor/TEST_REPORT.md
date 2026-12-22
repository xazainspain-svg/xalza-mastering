# TEST REPORT — XAZA Resonance Suppressor 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 26 aserciones
Ruido LCG portable con pendiente (polo 0,6). Salida literal:
```
[latency] 44100 Hz: impulse at 1024 (N = 1024); selectivity 24 dB: max |out - delayed in| 0.00e+00; default settings on noise: level -0.024 dB
[latency] 48000 Hz: impulse at 1024 (N = 1024); selectivity 24 dB: max |out - delayed in| 0.00e+00; default settings on noise: level -0.022 dB
[latency] 96000 Hz: impulse at 2048 (N = 2048); selectivity 24 dB: max |out - delayed in| 0.00e+00; default settings on noise: level -0.030 dB
[resonance] 2.5 kHz tone -11.97 dB; noise 400-1200 Hz +0.001 dB, 5-10 kHz -0.031 dB
[range] region 5-16 kHz: 1.25 kHz tone -0.053 dB
[ms] side-only resonance: Mid detection +0.000 dB, Side detection -11.97 dB (mid noise +0.0000 dB)
[mix] delta vs (processed - delayed dry): max error 7.45e-09
All tests passed (26 assertions in 7 test cases)
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia (impulso) | = N | 1024 / 1024 / 2048 |
| Sin exceso (Selectivity 24) | salida = entrada retrasada, error < 1e-6 | 0 |
| Ruido con ajustes por defecto | nivel ±0,2 dB | −0,022 … −0,030 dB |
| Resonancia 2,5 kHz, Depth 12 | tono < −6 dB; ruido ±0,5 dB | −11,97; +0,001 / −0,031 dB |
| Pico 2 oct. fuera de la región | ±0,1 dB | −0,053 dB |
| Mid only / Side only (resonancia en Side) | ±0,5 / < −6 dB; Mid ±0,01 dB | +0,000 / −11,97; +0,0000 dB |
| Mix 0 / Delta | seco retrasado exacto; delta = procesado − seco | exacto; 7,5e-9 |
| Bloques 1 / 37 / 512 / 4096 | idéntico | OK |
| NaN/inf, mono | finita; mono impulso exacto | OK |

Primera versión de la prueba (documentado): pedía salida = entrada retrasada con ajustes por defecto sobre ruido y falló (error 7,9e-3: el ruido tiene bins que sobresalen 6 dB). Se cambió a nivel ±0,2 dB con ajustes por defecto y exactitud con Selectivity 24. La prueba de región con el pico a una octava del borde dio −0,85 dB (el borde de 4.º orden aún deja 1/17 del recorte); se movió a dos octavas.

## Render (Benchmarks/results/resonances_render.csv, Documentation/resonances_render.png)
Ruido + tonos a 300 / 1200 / 2500 / 6000 Hz, Depth 12: −7,86 / −11,44 / −11,97 / −11,92 dB.

## Sanitizers
ASan + UBSan (GCC, -O1): 7/7 pruebas, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/reso_bench.csv; estéreo, bloques de 256)
Stereo / M-S: 1,21 / 1,48 % @44,1; 1,32 / 2,09 % @48; 4,53 / 5,37 % @96; 11,04 / 13,05 % @192 kHz de un núcleo.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
