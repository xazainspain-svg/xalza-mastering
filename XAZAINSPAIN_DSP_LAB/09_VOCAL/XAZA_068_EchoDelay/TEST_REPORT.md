# Test report — XAZA Echo Delay 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: tiempo de eco exacto a la muestra y pico 1 (Clean); relación entre repeticiones ±0,05 dB; Ping-Pong > 60 dB de separación; filtros del bucle ±0,5 dB de passDb hasta la repetición 3; wow ±10 % del ajuste; ducking ±0,3 dB; Mix 0 exacto; feedback 100 % estable (pico < 6); bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] time 1 ms: echo at sample 48 (expected 48), peak 1.000000
[MEDIDO] time 125 ms: echo at sample 6000 (expected 6000), peak 1.000000
[MEDIDO] time 500 ms: echo at sample 24000 (expected 24000), peak 1.000000
[MEDIDO] time 1999 ms: echo at sample 95952 (expected 95952), peak 1.000000
[MEDIDO] 120 BPM dotted 1/8: echo at 375.000 ms
[MEDIDO] feedback 0.25: repeat-to-repeat ratio error max 0.0000 dB (target -12.04 dB)
[MEDIDO] feedback 0.50: repeat-to-repeat ratio error max 0.0000 dB (target -6.02 dB)
[MEDIDO] feedback 0.90: repeat-to-repeat ratio error max 0.0000 dB (target -0.92 dB)
[MEDIDO] ping-pong: echo 1 L/R 300.0 dB, echo 2 R/L 294.0 dB, echo 2 / echo 1 -6.02 dB
[MEDIDO] dual: L echo at 4800, R echo at 7200
[MEDIDO] char 0   100 Hz repeat 3: -43.07 dB (predicted -43.11)
[MEDIDO] char 0  1000 Hz repeat 3: -6.23 dB (predicted -6.23)
[MEDIDO] char 0  8000 Hz repeat 3: -35.35 dB (predicted -35.35)
[MEDIDO] char 1   100 Hz repeat 3: -43.07 dB (predicted -43.11)
[MEDIDO] char 1  1000 Hz repeat 3: -6.33 dB (predicted -6.33)
[MEDIDO] char 1  8000 Hz repeat 3: -43.88 dB (predicted -43.88)
[MEDIDO] char 3   100 Hz repeat 3: -43.06 dB (predicted -43.12)
[MEDIDO] char 3  1000 Hz repeat 3: -6.93 dB (predicted -6.93)
[MEDIDO] char 3  8000 Hz repeat 3: -82.24 dB (predicted -82.31)
[MEDIDO] wow 0.5: pitch deviation +/-0.260 % (setting 0.250 %)
[MEDIDO] wow 1.0: pitch deviation +/-0.521 % (setting 0.500 %)
[MEDIDO] ducking 50 % with a 0 dBFS tone: echoes -11.87 dB (expected -12)
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] char 0 feedback 100 % drive max, 20 s full-scale noise: peak 4.25, finite 1
[MEDIDO] char 1 feedback 100 % drive max, 20 s full-scale noise: peak 0.08, finite 1
[MEDIDO] char 2 feedback 100 % drive max, 20 s full-scale noise: peak 0.09, finite 1
[MEDIDO] char 3 feedback 100 % drive max, 20 s full-scale noise: peak 0.09, finite 1
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (33 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (33 assertions in 6 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
clean,44100,213.5,0.942
tape,44100,300.6,1.325
clean,48000,182.7,0.877
tape,48000,224.2,1.076
clean,96000,162.5,1.560
tape,96000,265.6,2.550
clean,192000,213.5,4.100
tape,192000,299.6,5.753
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
