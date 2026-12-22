# Test report — XAZA Vocal Leveler 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: curva estática ±0,25 dB (seno 1 kHz, detector RMS 5 ms); make-up −18 ±0,25 dB; puerta ±0,25 dB; neutro bit a bit con latencia 96 @48k; techo ≤ +1e-5 dB y > −0,5 dB del techo; puerta cierra a ±2 ms de la previsión y reabre < 2 ms; release creciente y ±25 % de ln10·τ; bloques 480/37 idénticos; mono = estéreo idéntico ±1e-6.

## Tests (Catch2)
```
[MEDIDO] static curve, compression 0/40/100, levels -50..-3 dBFS RMS: worst deviation 0.046 dB
[MEDIDO] compression 40: -18 dBFS RMS in -> -18.007 dBFS RMS out (auto make-up 0.16 dB)
[MEDIDO] compression 100: -18 dBFS RMS in -> -18.046 dBFS RMS out (auto make-up 15.00 dB)
[MEDIDO] gate -50: -70 dBFS RMS -> gain -40.00 dB (static -40.00)
[MEDIDO] gate -50: -60 dBFS RMS -> gain -29.80 dB (static -30.00)
[MEDIDO] gate -50: -52 dBFS RMS -> gain -5.80 dB (static -6.00)
[MEDIDO] gate -50: -45 dBFS RMS -> gain -0.00 dB (static 0.00)
[MEDIDO] neutral: latency 96 samples (2 ms @48k), max difference to delayed input 0
[MEDIDO] ceiling -1 dB, compression 0, output +12, noise in peak -0.00 dBFS: out peak -1.000000 dBFS (-2.90e-07 dB over)
[MEDIDO] ceiling -1 dB, compression 60, output +12, noise in peak -0.00 dBFS: out peak -1.000000 dBFS (-2.90e-07 dB over)
[MEDIDO] ceiling -6 dB, compression 0, output +12, noise in peak -0.00 dBFS: out peak -6.000000 dBFS (-4.91e-07 dB over)
[MEDIDO] ceiling -6 dB, compression 60, output +12, noise in peak -0.00 dBFS: out peak -6.000000 dBFS (-4.91e-07 dB over)
[MEDIDO] gate -40, level step -20 -> -60 dBFS: gain starts falling after 73.2 ms (predicted 73.0 = detector + 50 ms hold), reaches -39 dB after 368.2 ms
[MEDIDO] gate re-open (-60 -> -20 dBFS): within 1 dB after 1.83 ms
[MEDIDO] release 0: 90 % recovery from -18.2 dB in 152 ms (time constant 60 ms, ln 10 = 138 ms)
[MEDIDO] release 1: 90 % recovery from -18.2 dB in 359 ms (time constant 150 ms, ln 10 = 345 ms)
[MEDIDO] release 2: 90 % recovery from -18.2 dB in 935 ms (time constant 400 ms, ln 10 = 921 ms)
[MEDIDO] blocks 480 vs 37: max difference 0; mono vs identical stereo: 0
All tests passed (27 assertions in 5 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (27 assertions in 5 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
sample_rate,ns_per_stereo_frame,percent_of_one_core
44100,126.7,0.559
48000,128.6,0.617
96000,128.6,1.234
192000,125.6,2.412
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
