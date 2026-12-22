# TEST REPORT — XAZA Precision Comp 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK
Salida literal:
```
Randomness seeded to: 2484860344
latency 480 samples; peaks -30.5 dBFS (threshold -18, knee 6): 6 of 6 styles (lookahead 0 .. 10 ms) give the delayed input: 6
Clean: threshold -30, 6:1, knee 12, range 12 dB, auto gain +6.00 dB: worst error vs formula 0.0000 dB
Bus  : threshold -30, 6:1, knee 12, range 12 dB, auto gain +6.00 dB: worst error vs formula 0.0000 dB
Vocal: threshold -30, 6:1, knee 12, range 12 dB, auto gain +6.00 dB: worst error vs formula 0.0000 dB
Bass : threshold -30, 6:1, knee 12, range 12 dB, auto gain +6.00 dB: worst error vs formula 0.0000 dB
Punch: threshold -30, 6:1, knee 12, range 12 dB, auto gain +6.00 dB: worst error vs formula 0.0000 dB
Opto : threshold -30, 6:1, knee 12, range 12 dB, auto gain +6.00 dB: worst error vs formula 0.0000 dB
step to 0 dBFS, attack 1 ms: lookahead 0 -> reduction starts 0 samples early, output peak -0.59 dBFS; lookahead 5 ms -> 240 samples early (240 = 5 ms), output peak -28.31 dBFS
50 Hz: gain -13.08 dB, with SC HPF 500 Hz 0.00 dB; 10 kHz: gain -13.10 dB, with SC LPF 1 kHz 0.00 dB; audition HPF 500 Hz on 50 Hz: -40.01 dB (filter -40.01 dB)
Clean: GR 24 -> 3 dB in 415.9 ms (formula 415.9 ms)
Bus  : GR 24 -> 3 dB in 765.9 ms (formula 765.9 ms)
Opto : GR 24 -> 3 dB in 1115.9 ms (formula 1115.9 ms)
right -40 dBFS next to a 0 dBFS left: link 0 gain -0.00000 dB, link 100 % gain -22.500 dB (left -22.500 dB)
Mix 0: max |out - delayed in| = 0
blocks 512 / 37 / 1, six styles, lookahead, filters, link 40 %, auto gain: max difference 0
===============================================================================
All tests passed (22 assertions in 7 test cases)
```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 7/7 (22 aserciones), sin informes.

## Render (Benchmarks/prc_render)
`results/lookahead_step.csv` y `results/style_release.csv`. Gráfica: `Documentation/lookahead_and_styles.png`.

## CPU (Benchmarks/prc_bench, results/prc_bench.csv)
Estéreo, bloques de 256, umbral −30, lookahead 5 ms, SC HPF + LPF:
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
clean,44100,172.3,0.760
clean,48000,175.7,0.844
clean,96000,176.7,1.696
clean,192000,171.1,3.285
bus,44100,193.8,0.855
bus,48000,191.2,0.918
bus,96000,195.1,1.872
bus,192000,197.1,3.784
vocal,44100,170.0,0.750
vocal,48000,171.5,0.823
vocal,96000,171.8,1.649
vocal,192000,176.1,3.381
bass,44100,168.9,0.745
bass,48000,181.6,0.872
bass,96000,174.3,1.673
bass,192000,177.3,3.404
punch,44100,177.6,0.783
punch,48000,129.7,0.622
punch,96000,124.0,1.191
punch,192000,122.8,2.357
opto,44100,123.8,0.546
opto,48000,163.9,0.787
opto,96000,193.0,1.853
opto,192000,198.6,3.813
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
