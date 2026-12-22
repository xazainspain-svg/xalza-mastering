# TEST REPORT — XAZA Mid Side 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 9/9 OK, 47 aserciones
Salida literal:
```
[neutral] forced encode/decode max error 0 (-400.0 dBFS)
[gains] mid -12.0000 dB (target -12), side 6.0000 dB (target +6), leakage mid->side -159.0, side->mid -165.6 dBFS
[width] width 2: side +6.0206 dB (target +6.0206), mid +0.00000 dB
[monobass] 120 Hz: side @40 Hz -38.28 dB, mid @40 Hz +0.0000 dB, side @2k -0.0001 dB, mid @2k +0.0000 dB, hard-left 2k leak to R -104.0 dB
[meter] correlation mono 1.0000 (mono sum +0.00 dB), inverted -1.0000 (-60.0 dB), independent 0.0140 (-2.95 dB)
[automation] max sample step: steady 0.00393, during/after switch 0.00362
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Neutro | salida = entrada bit a bit; forzado ≤ 1e-7 | idéntica; forzado error 0 |
| Mid −12 / Side +6 | ±0,01 dB; fuga < −120 dBFS | −12,0000 / +6,0000; fuga −159 / −166 dBFS |
| Width 0 / 2 | L = R = M; Side +6,0206 ±0,001 dB | exacto; +6,0206 dB, Mid +0,00000 |
| Mono Bass 120 Hz | Side @40 Hz < −35 dB; Mid ±0,01 dB; Side @2 kHz ±0,05; izquierda pura a 2 kHz no se filtra a R (< −40 dB) | −38,28 / +0,0000 / −0,0001 / −104 dB |
| Correlación / suma mono | mono > 0,9999; invertido < −0,9999; independiente \|ρ\| < 0,05; suma mono 0 / ≤ −59 / −3 ±0,3 dB | 1,0000 / −1,0000 / 0,014; 0,00 / −60 / −2,95 dB |
| Escucha, M/S E/S, swap, polaridad, balance | ≤ 1e-7 (2e-7 en ida y vuelta M/S) | OK |
| Bloques 1 / 37 / 512 / 4096 | salida idéntica | OK |
| Automatización (width, polaridad, mono bass, listen a la vez) | salto máx. entre muestras < 2 × régimen | 0,00362 frente a 0,00393 |
| NaN/inf, mono | salida finita; mono = ganancia Mid | OK |

## Respuesta Mono Bass (Benchmarks/results/monobass_response.csv, 1/8 oct, 10 Hz–20 kHz)
Mid: desviación máxima 0,0002 dB en todo el rango para los cortes 60/120/250 Hz. Side: ≈ −6 dB en el corte (interpolado: −7,10 dB a 113 Hz, −5,55 dB a 123 Hz con corte 120), −38,3 dB a fc/3.

## Sanitizers
ASan + UBSan (GCC, -O1): 9/9 pruebas, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256)
Todo activo: 0,10 % @44,1/48 kHz, 0,21 % @96 kHz, 0,47 % @192 kHz de un núcleo. Neutro: 0,09 % @48 kHz.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
