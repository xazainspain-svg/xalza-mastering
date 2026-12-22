# TEST REPORT — XAZA FET Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK
Salida literal:
```
Randomness seeded to: 2828543397
latency 47 samples; peaks -24.4 dBFS (threshold -20, knee 6): output = delayed input: yes
ratio 4   : worst error vs formula 0.0000 dB, slope above knee 0.2500 dB/dB (theory 0.2500)
ratio 8   : worst error vs formula 0.0000 dB, slope above knee 0.1250 dB/dB (theory 0.1250)
ratio 12  : worst error vs formula 0.0000 dB, slope above knee 0.0833 dB/dB (theory 0.0833)
ratio 20  : worst error vs formula 0.0000 dB, slope above knee 0.0500 dB/dB (theory 0.0500)
ratio All : worst error vs formula 0.0000 dB, slope above knee -0.1500 dB/dB (theory -0.1500)
attack    20 us: 63 % after 1 samples (20.8 us), theory 0.96 samples
attack   200 us: 63 % after 10 samples (208.3 us), theory 9.60 samples
attack   800 us: 63 % after 39 samples (812.5 us), theory 38.40 samples
release   50 ms: 63 % after 50.02 ms
release  300 ms: 63 % after 300.02 ms
release 1100 ms: 63 % after 1100.02 ms
Color 100 %, -60 dBFS 1 kHz: gain 0.0001 dB
Color 100 %, -24 dBFS 1 kHz: THD -45.7 dB, H3 -45.7 dBc
Color 100 %, -24 dBFS 15 kHz: worst alias component -142.9 dBc
Color off, -24 dBFS 1 kHz: H3 -172.3 dBc
  20 Hz -0.0000
  100 Hz -0.0000
  1000 Hz 0.0001
  5000 Hz 0.0024
  10000 Hz 0.0073
  15000 Hz 0.0097
  18000 Hz 0.0060
  20000 Hz -0.0108
Color 1 %, -40 dBFS: worst deviation 20 Hz .. 20 kHz 0.0108 dB
impulse at 10 -> colour path peak at 57 (latency 47)
Mix 0: max |out - delayed in| = 0
blocks 512 / 37 / 1: max difference 0
===============================================================================
All tests passed (27 assertions in 6 test cases)

```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 6/6 (27 aserciones), sin informes.

## Render (Benchmarks/fet_render)
results/static_curves.csv (Input +12 dB, 4/8/12/20/All) y results/harmonics.csv (Color 25/50/100 %):
```
k,color25,color50,color100
1,0.00,0.00,0.00
2,-200.00,-200.00,-200.00
3,-81.61,-69.61,-45.74
4,-200.00,-200.00,-200.00
5,-151.49,-137.92,-89.86
6,-200.00,-200.00,-200.00
7,-154.07,-148.75,-133.70
8,-200.00,-200.00,-200.00
9,-160.49,-152.53,-146.69
```
Gráfico: Documentation/curves_and_harmonics.png.

## CPU (Benchmarks/fet_bench, results/fet_bench.csv)
```
color,sample_rate,ns_per_stereo_frame,percent_of_one_core
off,44100,259.2,1.143
off,48000,244.4,1.173
off,96000,259.7,2.494
off,192000,243.8,4.680
on,44100,569.3,2.510
on,48000,802.6,3.853
on,96000,802.9,7.708
on,192000,800.5,15.370
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
