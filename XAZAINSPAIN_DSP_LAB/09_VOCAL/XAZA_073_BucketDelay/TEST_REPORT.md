# Test report — XAZA Bucket Delay 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: primer eco frente al modelo < 1e-5 y silencio antes de T; −6,02 ±0,1 dB en f_c y ±0,05 dB de la previsión; feedback ±0,02 dB; ping-pong ≥ 30 dB de separación; modulación ±(10 % + 0,3) cents; feedback 120 % finito y pico < 8; mix 0 exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] 2048 line, 40 ms: bandwidth 10240 Hz, max |echo - model| 7.17e-09 (model peak 0.392)
[MEDIDO] 2048 line, 300 ms: bandwidth 1365 Hz, max |echo - model| 1.98e-09 (model peak 0.057)
[MEDIDO] 2048 line, 1200 ms: bandwidth 341 Hz, max |echo - model| 4.79e-10 (model peak 0.014)
[MEDIDO] 8192 line, 40 ms: bandwidth 21600 Hz, max |echo - model| 1.14e-08 (model peak 0.718)
[MEDIDO] 8192 line, 300 ms: bandwidth 5461 Hz, max |echo - model| 7.42e-09 (model peak 0.222)
[MEDIDO] 8192 line, 1200 ms: bandwidth 1365 Hz, max |echo - model| 1.98e-09 (model peak 0.057)
[MEDIDO] 4096 line, 100 ms: f_c 8192 Hz, echo at f_c -6.02 dB vs 50 Hz (prediction -6.02)
[MEDIDO] 4096 line, 300 ms: f_c 2731 Hz, echo at f_c -6.02 dB vs 50 Hz (prediction -6.02)
[MEDIDO] 4096 line, 900 ms: f_c 910 Hz, echo at f_c -6.02 dB vs 50 Hz (prediction -6.02)
[MEDIDO] feedback 50 %: repeat-to-repeat ratio error 0.0000 dB (expected -6.021 dB per repeat)
[MEDIDO] ping-pong (input L only): echo 1 energy L 15 / R 0, echo 2 L 0 / R 15
[MEDIDO] modulation 5 cents @1 Hz: measured +5.08 / -5.06 cents
[MEDIDO] modulation 25 cents @1 Hz: measured +25.26 / -25.73 cents
[MEDIDO] feedback 120 %, drive 0 %, full-scale noise 10 s: peak 5.54, finite 1
[MEDIDO] feedback 120 %, drive 100 %, full-scale noise 10 s: peak 0.21, finite 1
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (31 assertions in 5 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (31 assertions in 5 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
linear,44100,126.3,0.557
drive,44100,232.4,1.025
linear,48000,127.2,0.610
drive,48000,230.7,1.107
linear,96000,126.0,1.210
drive,96000,207.8,1.994
linear,192000,110.9,2.129
drive,192000,216.9,4.165
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
