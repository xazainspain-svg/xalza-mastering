# TEST REPORT — XAZA AB Compare 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK
Salida literal:
```
listen A: output identical to the input: yes
short-term, B +7 dB: A -21.43 LUFS, B -13.98 LUFS, gain on B -7.458 dB, output -21.43 LUFS (error -0.003 LU)
short-term, B -9 dB: A -21.43 LUFS, B -29.98 LUFS, gain on B +8.542 dB, output -21.43 LUFS (error -0.003 LU)
integrated, B +7 dB: A -21.43 LUFS, B -13.98 LUFS, gain on B -7.449 dB, output -21.43 LUFS (error -0.000 LU)
integrated, B -9 dB: A -21.43 LUFS, B -29.98 LUFS, gain on B +8.551 dB, output -21.43 LUFS (error -0.000 LU)
match off, trim -3 dB: max error against B x 0.7079 = 2.07e-08
B silent after 6 s: gain at 6 s +5.577 dB, at 10 s +6.015 dB
fade 20 ms (960 samples), B = -A: largest step 0.06526 before, 0.06526 during/after (bound 0.06630); after the fade max |out - B| = 1.36e-20
mono with L = -R: output peak 2.7e-15
listen B with no sidechain: output peak 0, reference present 0
block    1: max output difference 0, integrated A -21.422 vs -21.422
block   37: max output difference 0, integrated A -21.422 vs -21.422
block 4096: max output difference 0, integrated A -21.422 vs -21.422
===============================================================================
All tests passed (24 assertions in 6 test cases)

```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 6/6, sin informes.

## Render (Benchmarks/abc_render, results/match_gain.csv)
A constante; B +6 dB (0–10 s), −6 dB (10–20 s), silencio (20–24 s). Ganancia sobre B:
```
time_s,gain_short_term_db,gain_integrated_db
5.01,-6.451,-6.445
9.91,-6.460,-6.451
10.51,-6.021,-6.397
12.01,-2.816,-6.387
13.01,2.918,-6.388
15.01,5.550,-6.389
19.91,5.556,-3.762
21.01,6.005,-3.707
23.91,6.005,-3.706
```
Short-Term sigue el cambio en unos 3 s y mantiene el valor en el silencio (+5,55 → +6,01 dB). Integrated promedia todo desde el reset.

## CPU (Benchmarks/abc_bench, results/abc_bench.csv)
```
sample_rate,ns_per_stereo_frame,percent_of_one_core
44100,235.2,1.037
48000,122.0,0.586
96000,92.3,0.886
192000,39.5,0.759
```
(44,1 kHz es la primera pasada, con calentamiento de caché)

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
