# TEST REPORT — XAZA Multiband Imager 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 4/4 OK
Salida literal:
```
neutral: worst mid/side deviation 0.00000 dB
mono sum (all widen 100 %, widths 0/200/50/150 %): worst deviation 0.00000 dB
side at    25 Hz: -54.52 dB
side at   400 Hz: -0.07 dB
side at 16000 Hz: +6.01 dB
mono noise, widen band 3 only: band correlation +1.000 +1.000 +0.001 +1.000, overall +0.776
block 1: max difference 0
block 37: max difference 0
block 4096: max difference 0
All tests passed (43212 assertions in 4 test cases)

```
| Prueba | Criterio | Resultado |
|---|---|---|
| Neutro | Mid y Side ±0,01 dB (30 Hz–12 kHz) | 0,00000 dB |
| Suma mono con todo al máximo | ±0,01 dB | 0,00000 dB |
| Independencia de bandas | Low 0 %: < −30 dB a 25 Hz; Low Mid ±0,1 a 400 Hz; High 200 %: +6,02 ±0,15 a 16 kHz | −54,52 / −0,07 / +6,01 dB |
| Ensanchar solo High Mid (ruido mono) | su correlación < 0,2; demás > 0,999 | +0,001; +1,000 ×3 |
| Bloques 1 / 37 / 4096 vs 512 | idéntico | 0 |
| Mono / NaN-inf | paso exacto; finito | OK |

## Render (Benchmarks/results/band_correlation.csv, Documentation/band_correlation.png)
Correlación de cada banda frente a su Widen con ruido blanco mono: 0,88 / 0,60 / 0,28 / 0,00 a 25 / 50 / 75 / 100 % en las 4 bandas (teoría 0,88 / 0,60 / 0,28 / 0,00). Global con High al 100 %: 0,16; con Low al 100 %: 0,99 (poca energía en esa banda con ruido blanco).

## Sanitizers
ASan + UBSan (GCC, -O1): 4/4, sin informes.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/mbi_bench.csv; estéreo, bloques de 256)
0,51 % @44,1, 0,40 % @48, 0,79 % @96, 1,56 % @192 kHz de un núcleo.

## No verificado
- Prueba en DAW (pendiente del usuario). Cambiar Size salta las longitudes de los pasa-todo sin fundido (posible clic al moverlo, no medido).
