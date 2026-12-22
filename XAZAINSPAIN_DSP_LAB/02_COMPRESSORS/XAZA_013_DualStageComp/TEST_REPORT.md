# TEST REPORT — XAZA Dual Stage Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK
Salida literal:
```
Randomness seeded to: 2971996652
latency 47 samples; both stages off at -1 dBFS: delayed input yes; both on, peaks -32 dBFS: delayed input yes
stage 1 + 2, stage 2 ratio 1.2: worst error vs formula 0.0000 dB
stage 1 + 2, stage 2 ratio 2.0: worst error vs formula 0.0000 dB
stage 1 + 2, stage 2 ratio 6.0: worst error vs formula 0.0000 dB
stage 1 only, stage 2 ratio 1.2: worst error vs formula 0.0000 dB
stage 2 only, stage 2 ratio 1.2: worst error vs formula 0.0000 dB
stage 2 only, stage 2 ratio 2.0: worst error vs formula 0.0000 dB
stage 2 only, stage 2 ratio 6.0: worst error vs formula 0.0000 dB
50 ms burst: GR -7.79 dB, 90 % recovered after 426 ms; 8 s burst: GR -11.99 dB, 90 % recovered after 2108 ms; gain 500 ms after the long burst -3.505 dB (model -3.438 dB)
stage 2: 63 % of -25.00 dB after 1.979 ms (attack 2 ms); release -20 -> -20/e dB in 100.00 ms (release 100 ms)
Warm: -60 dBFS gain 0.0002 dB; -6 dBFS 1 kHz: H2 -27.0 dBc, H3 -35.1 dBc, DC -183.1 dBFS; 15 kHz worst alias -132.0 dBc
Iron: -60 dBFS gain 0.0002 dB; -6 dBFS 1 kHz: H2 -300.0 dBc, H3 -34.1 dBc, DC -300.0 dBFS; 15 kHz worst alias -132.1 dBc
Side 0.01 under a 0.5 Mid: M/S gain -0.0000 dB, Link gain -18.11 dB
Mix 0: max |out - delayed in| = 0
blocks 512 / 37 / 1: max difference 0
===============================================================================
All tests passed (27 assertions in 7 test cases)
```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 7/7 (27 aserciones), sin informes.

## Render (Benchmarks/dst_render)
`results/series_curve.csv` y `results/stage1_recovery.csv`. Gráfica: `Documentation/stages.png`.

## CPU (Benchmarks/dst_bench, results/dst_bench.csv)
Estéreo, bloques de 256, las dos etapas, M/S:
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
clean,44100,496.0,2.187
clean,48000,492.9,2.366
clean,96000,495.9,4.760
clean,192000,498.2,9.565
warm,44100,967.7,4.267
warm,48000,969.3,4.653
warm,96000,979.0,9.399
warm,192000,968.6,18.598
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
