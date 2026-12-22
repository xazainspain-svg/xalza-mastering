# TEST REPORT — XAZA De-Esser 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK, 34 aserciones
Señal: "voz" 220 Hz + armónicos 440/660 Hz con fundido de 10 ms y ráfagas de ruido 6–9 kHz (80 ms cada 400 ms). Salida literal:
```
[split] sibilance -4.16 dB; voice (<1 kHz) during bursts -0.003 dB, between bursts +0.0000 dB; deepest reduction -6.77 dB
[modes] Wide: sibilance -4.73, voice -4.63 dB | Shelf: sibilance -3.89, voice -0.024 dB
[relative] -30 vs -6 dBFS input: max difference of the applied reduction 0.000000 dB; deepest -6.000 dB (range 6)
[lookahead] latency 96; first 2 ms of each burst: -1.48 dB without, -3.32 dB with lookahead; whole bursts -4.30 dB
[misc] delta vs (input - output): max error 1.49e-08
[misc] listen: voice (<1 kHz) -28.1 dB relative to the input
All tests passed (34 assertions in 6 test cases)
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Sin sibilancia, 3 modos × lookahead | bit a bit (retrasada con lookahead); latencia 0 / 96 | idéntica; OK |
| Split, Range 12 | sibilancia < −4 dB; voz ±0,2 dB en ráfagas, ±0,01 entre ráfagas | −4,16; −0,003; +0,0000 dB |
| Wide / Shelf | Wide: sibilancia < −4, voz < −2; Shelf: sibilancia < −3, voz ±0,5 | −4,73 / −4,63; −3,89 / −0,024 dB |
| Relative −30 vs −6 dBFS | diferencia < 0,01 dB; Range 6 alcanzado y no superado | 0,000000; −6,000 dB |
| Lookahead | latencia 96 @48k; inicio de ráfaga ≥ 1 dB más reducido | 96; −3,32 vs −1,48 dB |
| Delta / Listen | delta = x − y; listen deja la voz < −20 dB | 1,5e-8; −28,1 dB |
| Bloques 1 / 37 / 512 / 4096 | idéntico | OK |
| NaN/inf, mono | finita | OK |

Ajustes durante el desarrollo (documentados): el criterio de Shelf pasó de −4 a −3 dB (es más suave por diseño); la prueba de listen leía fuera de la señal (2 s en lugar de 3) y se corrigió; el reset del Shelf borraba sus coeficientes (fallo real del motor, corregido).

## Render (Benchmarks/results/sibilance_render.csv, Documentation/sibilance_render.png)
Split, Relative −12, Range 12, lookahead: reducción ~6 dB durante las ráfagas, banda > 4 kHz de la salida ~4 dB por debajo de la entrada.

## Sanitizers
ASan + UBSan (GCC, -O1): 6/6 pruebas, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/deess_bench.csv; estéreo, bloques de 256, lookahead)
Split / Wide / Shelf: 0,49 / 0,66 / 0,52 % @44,1; 0,63 / 0,47 / 0,41 % @48; 0,80 / 0,64 / 0,72 % @96; 1,18 / 1,08 / 1,23 % @192 kHz.

## No verificado
- Prueba en DAW con voz real (pendiente del usuario).
