# TEST REPORT — XAZA True Peak Limiter 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor, 4 núcleos). Todo lo de este informe es **MEDIDO** salvo que se indique.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK, 960 168 aserciones
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia | pico de correlación = latencia anunciada (44,1/48/96 kHz, 1x/2x/4x, lookahead 0,5/2/5 ms); 1x bit a bit | OK; 510 / 535 / 847 muestras |
| Techo true peak | TP (16x, 128 tomas) ≤ techo; 7 señales × 3 fs × 3 factores × drive 6/18 dB × techo −1/−0,1 | OK, peor caso **−0,0145 dB** bajo el techo |
| Independencia de bloque | bloques 1, 37, 512, 4096 idénticos bit a bit | OK |
| THD con ~1 dB de reducción (release 200 ms) | < −100 dB a 1 kHz, < −65 dB a 100 Hz | 1 kHz: −168,1 (1x), −153,6 (2x), −149,9 (4x); 100 Hz: −71,5 / −71,4 / −71,4 dB |
| Link estéreo | 0 %: canal bajo intacto bit a bit; 100 %: misma ganancia | OK; diferencia L/R 0,0000 dB |
| Release adaptativo | THD de 55 Hz con ~6 dB GR, release 30 ms | 0 %: −29,1 dB; 100 %: −38,2 dB. Recuperación tras un pico aislado de 5 ms: 91,3 ms vs 99,3 ms |
| Automatización (lookahead, release, techo, input cada 75 bloques) | salto máx. < 1,25 × el de un seno puro al techo; TP ≤ −1 | 0,0167 vs 0,0175; OK |
| Delta / gain match / NaN | delta = 0 bajo el techo; gain match = entrada retrasada (±1e−6); salida finita | OK |

Nota (MEDIDO): con la métrica "desviación típica de la reducción en ventanas de 50 ms" sobre material denso, el modo adaptativo **no** reduce el bombeo (0,37 → 0,41 dB). Su efecto medido es menos distorsión en graves con la misma recuperación. No se afirma "anti-bombeo".

## Sanitizers
ASan + UBSan (GCC, -O1) sobre las 8 pruebas del motor: **limpio**, 960 168 aserciones OK.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256, ~6 dB GR)
| fs | 1x | 2x | 4x |
|---|---|---|---|
| 44,1 kHz | 2,09 % | 2,82 % | 3,65 % |
| 48 kHz | 2,30 % | 3,02 % | 3,94 % |
| 96 kHz | 4,64 % | 6,16 % | 7,96 % |

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
- Comparación con limitadores comerciales (no disponibles).
