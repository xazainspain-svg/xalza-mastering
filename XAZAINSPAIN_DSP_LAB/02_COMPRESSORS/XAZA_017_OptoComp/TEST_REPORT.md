# TEST REPORT — XAZA Opto Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK
Salida literal:
```
Randomness seeded to: 1569337562
Peak Reduction 30 %, RMS -26 dB: output identical: yes
Compress: worst error vs formula 0.0000 dB, slope above knee 0.3333 (theory 0.3333)
Limit   : worst error vs formula 0.0000 dB, slope above knee 0.0833 (theory 0.0833)
after 50 ms burst: GR -8.24 dB, 50 % back in 73 ms, 90 % in 238 ms
after 8 s burst  : GR -13.33 dB, 50 % back in 141 ms, 90 % in 3478 ms (model 3466 ms)
50 Hz at -6 dBFS, Peak Reduction 60 %: gain -9.72 dB without SC HPF, -0.38 dB with 150 Hz
Mix 0: max |out - in| = 0
blocks 512 / 37 / 1: max difference 0
===============================================================================
All tests passed (13 assertions in 5 test cases)

```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 5/5 (13 aserciones), sin informes.

## Render (Benchmarks/opto_render)
results/static_curves.csv (Peak Reduction 50 %, Compress y Limit) y results/release_memory.csv (ganancia tras golpes de 50 ms y 8 s); gráfico en Documentation/curves_and_release.png.

## CPU (Benchmarks/opto_bench, results/opto_bench.csv)
```
mode,sample_rate,ns_per_stereo_frame,percent_of_one_core
compress,44100,63.7,0.281
compress,48000,88.8,0.426
compress,96000,76.5,0.734
compress,192000,64.9,1.246
limit,44100,59.7,0.263
limit,48000,58.4,0.280
limit,96000,60.1,0.577
limit,192000,66.4,1.275
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
