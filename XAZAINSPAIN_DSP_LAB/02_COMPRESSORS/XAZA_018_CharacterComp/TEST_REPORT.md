# TEST REPORT — XAZA Character Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK
Salida literal:
```
Randomness seeded to: 2507264548
latency 47 samples; peaks -24.4 dBFS (threshold -18, knee 8): output = delayed input: yes
1:1  : worst error vs formula 0.0000 dB, slope above knee 1.0000 (theory 1.0000)
2:1  : worst error vs formula 0.0000 dB, slope above knee 0.5000 (theory 0.5000)
3:1  : worst error vs formula 0.0000 dB, slope above knee 0.3333 (theory 0.3333)
4:1  : worst error vs formula 0.0000 dB, slope above knee 0.2500 (theory 0.2500)
6:1  : worst error vs formula 0.0000 dB, slope above knee 0.1667 (theory 0.1667)
10:1 : worst error vs formula 0.0000 dB, slope above knee 0.1000 (theory 0.1000)
20:1 : worst error vs formula 0.0000 dB, slope above knee 0.0500 (theory 0.0500)
Nuke : worst error vs formula 0.0000 dB, slope above knee 0.0000 (theory 0.0000)
attack  0.05 ms: 63 % after 3 samples (theory 2.40)
attack  1.00 ms: 63 % after 49 samples (theory 48.00)
attack 30.00 ms: 63 % after 1441 samples (theory 1440.00)
release   50 ms: 63 % after 50.00 ms
release 1000 ms: 63 % after 1000.00 ms
release 3600 ms: 63 % after 3600.00 ms
60 Hz -12 dBFS, Input +12 dB: gain -3.68 dB (Normal), 4.73 dB (HP)
6.5 kHz -20 dBFS, Input +12 dB: gain 3.42 dB (Normal), -1.92 dB (Band, +6 dB detector emphasis)
2nd: -60 dBFS gain 0.0001 dB; -12 dBFS 1 kHz: H2 -27.1 dBc, H3 -39.3 dBc, DC -188.7 dBFS; 15 kHz worst alias -133.2 dBc
3rd: -60 dBFS gain 0.0001 dB; -12 dBFS 1 kHz: H2 -300.0 dBc, H3 -37.8 dBc, DC -300.0 dBFS; 15 kHz worst alias -136.6 dBc
Clean: H3 -166.8 dBc
2nd -> 3rd: after the switch H2 -251.3 dBc, H3 -37.8 dBc; largest sample step around the switch 0.0331 (sine alone 0.0327)
Mix 0: max |out - delayed in| = 0
blocks 512 / 37 / 1: max difference 0
===============================================================================
All tests passed (42 assertions in 6 test cases)

```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 6/6 (42 aserciones), sin informes.

## Render (Benchmarks/chr_render)
results/static_curves.csv (Input +12 dB: 2/4/10/20/Nuke) y results/harmonics.csv (2nd y 3rd, 1 kHz a −12 dBFS):
```
k,second,third
1,0.00,0.00
2,-27.08,-200.00
3,-39.29,-37.83
4,-59.50,-200.00
5,-78.00,-74.02
6,-93.61,-200.00
7,-118.81,-110.19
```
Gráfico: Documentation/curves_and_harmonics.png.

## CPU (Benchmarks/chr_bench, results/chr_bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
clean,44100,250.2,1.103
clean,48000,260.2,1.249
clean,96000,258.3,2.480
clean,192000,359.9,6.909
second,44100,888.4,3.918
second,48000,889.6,4.270
second,96000,887.9,8.524
second,192000,889.1,17.071
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
