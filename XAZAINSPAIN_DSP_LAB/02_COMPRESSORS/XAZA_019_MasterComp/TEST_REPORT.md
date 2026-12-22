# TEST REPORT — XAZA Master Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK
Salida literal:
```
Randomness seeded to: 154343276
threshold -18, knee 6, crest 12, peaks -24.4 dBFS: output identical: yes
ratio 1.5, knee  0 dB: worst error vs formula 0.0000 dB
ratio 3.0, knee  6 dB: worst error vs formula 0.0000 dB
ratio 3.0, knee 24 dB: worst error vs formula 0.0000 dB
ratio 8.0, knee 12 dB: worst error vs formula 0.0000 dB
peak path (crest 0, peak release 200 ms, RMS release 50 ms): compression ends after 690.5 ms (theory 690.8 ms)
RMS path (crest 30, RMS release 500 ms, peak release 5 ms): compression ends after 418.4 ms (continuous model 418.6 ms)
clicks at -0.9 dBFS over a -26 dB RMS sine: deepest gain on the sine -3.88 dB with crest 6, -0.0000 dB with crest 24
right channel gain: link 0 -0.00000 dB, link 50 % -7.500 dB (formula -7.500), link 100 % -22.500 dB (left -22.500 dB)
Mix 0: max |out - in| = 0
blocks 512 / 37 / 1: max difference 0
===============================================================================
All tests passed (15 assertions in 6 test cases)
```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 6/6 (15 aserciones), sin informes.

## Render (Benchmarks/mst_render)
`results/static_curves.csv` (ratio 3, rodillas 0/12/24), `results/release_paths.csv` (recuperación por camino de pico y de RMS), `results/crest_clicks.csv` (ganancia sobre el seno con Crest 6/12/24). Gráfica: `Documentation/curves_and_detectors.png`.

## CPU (Benchmarks/mst_bench, results/mst_bench.csv)
Estéreo, bloques de 256, umbral −30, ratio 4:
```
knee_db,sample_rate,ns_per_stereo_frame,percent_of_one_core
0,44100,115.4,0.509
0,48000,111.7,0.536
0,96000,116.5,1.119
0,192000,101.1,1.941
12,44100,103.4,0.456
12,48000,103.5,0.497
12,96000,104.5,1.003
12,192000,104.4,2.005
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
