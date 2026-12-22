# TEST REPORT — XAZA Bus Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK
Salida literal:
```
threshold -6 dBFS, peaks -10.5 dBFS: output identical: yes
feed-forward ratio  1.5: worst error vs theory 0.0000 dB, measured ratio above knee 1.500 (theory 1.500)
feed-forward ratio  2.0: worst error vs theory 0.0000 dB, measured ratio above knee 2.000 (theory 2.000)
feed-forward ratio  4.0: worst error vs theory 0.0000 dB, measured ratio above knee 4.000 (theory 4.000)
feed-forward ratio 10.0: worst error vs theory 0.0000 dB, measured ratio above knee 10.000 (theory 10.000)
feedback     ratio  1.5: worst error vs theory 0.0000 dB, measured ratio above knee 1.333 (theory 1.333)
feedback     ratio  2.0: worst error vs theory 0.0000 dB, measured ratio above knee 1.500 (theory 1.500)
feedback     ratio  4.0: worst error vs theory 0.0000 dB, measured ratio above knee 1.750 (theory 1.750)
feedback     ratio 10.0: worst error vs theory 0.0000 dB, measured ratio above knee 1.900 (theory 1.900)
attack   0.1 ms: measured 0.104 ms
attack   1.0 ms: measured 1.000 ms
attack  10.0 ms: measured 10.021 ms
attack  30.0 ms: measured 30.000 ms
release    100 ms: measured 100.0 ms
release    300 ms: measured 300.0 ms
release    600 ms: measured 600.0 ms
release   1200 ms: measured 1200.0 ms
auto release after a 0.05 s burst: depth -15.00 dB, 63 % recovery 150 ms
auto release after a 5.00 s burst: depth -15.00 dB, 63 % recovery 1500 ms
mix 0: output identical to input: yes
block    1: max difference 0
block   37: max difference 0
block 4096: max difference 0
===============================================================================
All tests passed (32 assertions in 5 test cases)

```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 5/5, sin informes.

## Render (Benchmarks/bus_render)
results/static_curves.csv (FF/FB, ratios 2/4/10) y results/auto_release.csv; gráfico en Documentation/curves_and_release.png.

## CPU (Benchmarks/bus_bench, results/bus_bench.csv)
```
topology,sample_rate,ns_per_stereo_frame,percent_of_one_core
FF,44100,55.6,0.245
FF,48000,57.0,0.274
FF,96000,55.3,0.531
FF,192000,55.7,1.069
FB,44100,74.3,0.328
FB,48000,74.3,0.356
FB,96000,74.2,0.712
FB,192000,74.0,1.420
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
