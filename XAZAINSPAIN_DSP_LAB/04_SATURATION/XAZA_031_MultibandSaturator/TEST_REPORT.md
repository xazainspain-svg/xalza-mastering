# TEST REPORT — XAZA Multiband Saturator 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor, 4 núcleos). Todo es **MEDIDO** salvo que se indique. Ruido de prueba con LCG propio (idéntico en MSVC/Clang/GCC).

## Pruebas del motor (Tests/EngineTests.cpp) — 10/10 OK, 337 214 aserciones
| Prueba | Criterio | Resultado |
|---|---|---|
| Latencia / alineación | bandas apagadas = árbol LR4 de referencia retrasado la latencia; 44,1/48/96 kHz × 2/3/4 bandas × 2x/4x/8x; error < 1e−5 | OK; 127 / 127 / 63 muestras |
| Suma plana | bandas apagadas, 20 Hz–20 kHz, < 0,01 dB | 0,0000 dB (2, 3, 4 bandas) |
| Level Comp | −50 dBFS, drive 24 dB, 5 curvas × Even 0/60 %, ±0,1 dB | peor −0,007 dB |
| Armónicos | 102 Hz −12 dBFS, Soft 12 dB: H3 > −40 dBc; Even 0: H2 < −90 dBc; Even 50: H2 > −40 dBc | H3 −33,9 dBc; H2 −183,5 / −27,3 dBc |
| Aliasing (peor componente no armónica) | 15 kHz −6 dBFS, 18 dB. Guardas de regresión alrededor de lo medido | Hard: −23,9 (2x), −65,1 (4x), −72,5 (8x) dBc. Soft: −27,1 / −66,9 / −110,3 dBc |
| Aliasing caso típico | 5 kHz −6 dBFS, Soft 12 dB, < −60 dBc | −98,9 / −147,6 / −146,6 dBc |
| Aislamiento | banda grave (< 120 Hz) a 36 dB Hard, tono 5 kHz: THD < −100 dB | THD −175,8 dB; resto −171,4 dBc |
| Solo | solo banda k = banda k de referencia, error < 1e−5 | OK (3 bandas) |
| Independencia de bloque | bloques 1, 37, 512, 4096 idénticos bit a bit | OK |
| Automatización | todos los parámetros saltando cada 20 bloques (rampas 20 ms) con seno 110 Hz −12 dBFS; pico > 15 kHz < −80 dBFS | 8,86e−5 (−81 dBFS); extremos estáticos 3,6e−8 |
| Delta / mix 0 / NaN | delta con bandas apagadas = 0 exacto; mix 0 = árbol LR4; salida finita | OK |

Nota de automatización (MEDIDO): el transitorio de −81 dBFS sobre 15 kHz lo producen sobre todo las rampas de DRIVE (7,1e−5) y EVEN (2,8e−5); los cruces solos no lo provocan. Es inaudible en la práctica, pero no es cero.

## Sanitizers
ASan + UBSan (GCC, -O1) sobre las 10 pruebas: **limpio**.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256, todas las bandas con 12 dB de drive)
@48 kHz: 3 bandas 5,6 / 8,0 / 18,8 %; 4 bandas 5,5 / 9,7 / 18,3 % (2x / 4x / 8x) de un núcleo. Las repeticiones en este contenedor varían ±30 %.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario). CI Win/mac: workflow lab-multiband-saturator.
- Comparación de escucha con saturadores comerciales (no disponibles).
