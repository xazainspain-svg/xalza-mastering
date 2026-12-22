# TEST REPORT — XAZA Tone EQ 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 16 aserciones
Salida literal:
```
Randomness seeded to: 3193580437
neutral: bit-exact
style 0: processed vs design max |difference| 0.00000 dB
style 1: processed vs design max |difference| 0.00000 dB
style 2: processed vs design max |difference| 0.00000 dB
bell 1 oct: half-gain width +3 dB Clean 1.00 / Broad 1.75 oct; +12 dB Clean 1.00 / Broad 1.00 oct
low shelf +6 dB at 100 Hz: Broad 3.000 dB at f (first order); Contour lowest point above f -0.442 dB, Clean 0.000 dB
warm +4 / -2   auto gain -1.02 dB, pink noise out - in +0.024 dB
bright +6 air  auto gain -1.10 dB, pink noise out - in +0.014 dB
scoop          auto gain +0.08 dB, pink noise out - in -0.014 dB
loud +12 all   auto gain -10.13 dB, pink noise out - in -0.035 dB
mid input: L 4.000 R 4.000 dB (Mid band +4); side input: L -6.000 R -6.000 dB (Side band -6)
blocks 512 / 1 / 37 / 256: identical
+12 dB bell switched on: largest envelope step per 1 ms cycle 0.315 dB
===============================================================================
All tests passed (16 assertions in 7 test cases)
```
Criterios: neutro bit a bit; curva < 0,01 dB; Broad > 1,5× el ancho de Clean a +3 dB e igual (±0,01 oct) a +12 dB; estantería de 1.er orden +3 ± 0,05 dB en f; joroba Contour < −0,3 dB y Clean > −0,01 dB; ruido rosa salida − entrada < 0,1 dB; rutas ±0,01 dB; bloques idénticos; paso de envolvente < 1,5 dB por ms.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/tne_render)
`results/styles.csv`: campanas Clean / Broad a 1,5–12 dB y estantería +6 dB en los tres estilos; gráfica `Documentation/styles.png`.

## CPU (Benchmarks/tne_bench, results/bench.csv)
Estéreo, bloques de 256, 4 bandas, auto gain activado.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,19.0,0.084
static,48000,20.9,0.100
static,96000,21.1,0.203
static,192000,19.7,0.378
mid_side,44100,21.4,0.095
mid_side,48000,25.6,0.123
mid_side,96000,16.7,0.160
mid_side,192000,18.7,0.358
automated,44100,238.5,1.052
automated,48000,260.9,1.252
automated,96000,248.6,2.387
automated,192000,331.6,6.367
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 4 pasadas, 4 SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
