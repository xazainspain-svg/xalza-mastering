# TEST REPORT — XAZA Tube Opto Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK
Salida literal:
```
Randomness seeded to: 2224804744
latency 47 samples; colour 0, peaks -28 dBFS: output = delayed input: yes
ratio 1.5, knee 10 dB: worst error vs formula 0.0000 dB
ratio 3.0, knee 10 dB: worst error vs formula 0.0000 dB
ratio 10.0, knee 10 dB: worst error vs formula 0.0000 dB
attack 5 ms: 63 % after 5.98 ms (5 ms RMS window adds delay); release 200 ms, -20 -> -20/e dB: after 0.1 s burst 253.7 ms, after 8 s burst 848.4 ms
50 Hz -6 dBFS: gain with SC HPF off -11.96 dB, 200 Hz 0.00 dB
colour 100 %: -60 dBFS gain 0.0002 dB; -6 dBFS 1 kHz: H2 -23.4 dBc, H3 -28.8 dBc, DC -180.6 dBFS; 15 kHz worst alias -127.0 dBc
colour  50 %: -60 dBFS gain 0.0001 dB; -6 dBFS 1 kHz: H2 -29.9 dBc, H3 -35.3 dBc, DC -172.2 dBFS; 15 kHz worst alias -133.9 dBc
H2 amplitude 100 % / 50 %: 6.021 dB (half the distortion = 6.02 dB)
Side 0.01 under a 0.5 Mid: M/S gain -0.0000 dB, Link gain -16.10 dB
Mix 0: max |out - delayed in| = 0
blocks 512 / 37 / 1: max difference 0
===============================================================================
All tests passed (25 assertions in 7 test cases)
```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 7/7 (25 aserciones), sin informes.

## Render (Benchmarks/tub_render)
`results/static_curves.csv` y `results/release_memory.csv`. Gráfica: `Documentation/curves_and_memory.png`.

## CPU (Benchmarks/tub_bench, results/tub_bench.csv)
Estéreo, bloques de 256, umbral −30, M/S, SC HPF 100 Hz:
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
colour0,44100,264.4,1.166
colour0,48000,302.0,1.450
colour0,96000,268.6,2.579
colour0,192000,259.4,4.981
colour100,44100,571.8,2.521
colour100,48000,566.5,2.719
colour100,96000,537.7,5.162
colour100,192000,844.7,16.218
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
