# TEST REPORT — XAZA Multimode Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK
Salida literal:
```
Randomness seeded to: 3790417677
peaks -30.5 dBFS, threshold -18, knee 6: 9 of 9 mode/stereo combinations pass unchanged: 9 (M/S: |error| < 1e-8, float rounding of M/S matrix)
Clean   knee  0 dB: worst error vs formula 0.0000 dB
Clean   knee 12 dB: worst error vs formula 0.0000 dB
Program knee  0 dB: worst error vs formula 0.0000 dB
Program knee 12 dB: worst error vs formula 0.0000 dB
Smooth  knee  0 dB: worst error vs formula 0.0000 dB
Smooth  knee 12 dB: worst error vs formula 0.0000 dB
Clean: 63 % of -27.0 dB reached after 5.250 ms (attack 5 ms, plus 1 ms detector window); release from -20 dB to -20/e dB in 100.00 ms (release 100 ms)
GR 24 -> 3 dB, release 200 ms: Clean 415.9 ms (theory 415.9), Program 765.9 ms (theory 765.9)
50 Hz at -6 dBFS, attack 1 ms, release 30 ms: THD Clean -30.7 dB, Program -36.1 dB, Smooth -37.7 dB
50 Hz sine -6 dBFS: gain with sidechain HPF off -12.71 dB, HPF 200 Hz 0.00 dB
Side 0.01 under a loud Mid: M/S 0.010000 (gain -0.0000 dB), Link 0.001243 (gain -18.11 dB)
right channel -40 dBFS next to a 0 dBFS left: Dual gain -0.00000 dB, Link gain -22.50 dB
Mix 0: max |out - in| = 0
blocks 512 / 37 / 1, three modes, M/S, sidechain HPF: max difference 0
===============================================================================
All tests passed (21 assertions in 8 test cases)
```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 8/8 (21 aserciones), sin informes.

## Render (Benchmarks/mmc_render)
`results/release_modes.csv` y `results/attack_modes.csv` (los tres modos). Gráfica: `Documentation/modes.png`.

## CPU (Benchmarks/mmc_bench, results/mmc_bench.csv)
Estéreo, bloques de 256, umbral −30, ratio 4, M/S, SC HPF 100 Hz:
```
mode,sample_rate,ns_per_stereo_frame,percent_of_one_core
clean,44100,133.7,0.590
clean,48000,146.4,0.703
clean,96000,140.0,1.344
clean,192000,122.2,2.346
program,44100,125.0,0.551
program,48000,115.0,0.552
program,96000,130.6,1.254
program,192000,148.9,2.858
smooth,44100,136.8,0.603
smooth,48000,155.1,0.745
smooth,96000,143.4,1.377
smooth,192000,164.2,3.153
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
