# Test report — XAZA Vintage Verb 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO (respuesta al impulso; RT60 por integración de Schroeder en bandas RBJ).

Criterios: RT60 1 kHz ±10 % de Mid Decay; bandas 60 Hz / 2 kHz / 8 kHz (4.º orden) ±25 % de rt60At; límite de banda ±0,5 dB de la previsión; 12 bits en la rejilla 2^−11 (±1e-3 pasos); predelay; Mix 0 exacto; estabilidad (pico < 8); correlación de cola < 0,2; curtosis < 4,5 desde 150 ms; Width 0 mono exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] program 0 decay 0.8 s: RT60 @1 kHz 0.82 s (+3.0 %)
[MEDIDO] program 0 decay 2.5 s: RT60 @1 kHz 2.46 s (-1.5 %)
[MEDIDO] program 0 decay 6.0 s: RT60 @1 kHz 6.15 s (+2.6 %)
[MEDIDO] program 1 decay 0.8 s: RT60 @1 kHz 0.80 s (-0.4 %)
[MEDIDO] program 1 decay 2.5 s: RT60 @1 kHz 2.55 s (+2.1 %)
[MEDIDO] program 1 decay 6.0 s: RT60 @1 kHz 6.13 s (+2.2 %)
[MEDIDO] program 2 decay 0.8 s: RT60 @1 kHz 0.80 s (-0.0 %)
[MEDIDO] program 2 decay 2.5 s: RT60 @1 kHz 2.60 s (+4.0 %)
[MEDIDO] program 2 decay 6.0 s: RT60 @1 kHz 6.25 s (+4.2 %)
[MEDIDO] program 3 decay 0.8 s: RT60 @1 kHz 0.82 s (+1.9 %)
[MEDIDO] program 3 decay 2.5 s: RT60 @1 kHz 2.57 s (+2.8 %)
[MEDIDO] program 3 decay 6.0 s: RT60 @1 kHz 6.32 s (+5.3 %)
[MEDIDO] program 4 decay 0.8 s: RT60 @1 kHz 0.82 s (+2.8 %)
[MEDIDO] program 4 decay 2.5 s: RT60 @1 kHz 2.57 s (+2.6 %)
[MEDIDO] program 4 decay 6.0 s: RT60 @1 kHz 6.12 s (+2.0 %)
[MEDIDO] bass 4.0 s, treble cut 20000 Hz: RT60 60 Hz 3.93 (predicted 3.93), 2 kHz 2.13 (2.07), 8 kHz 2.05 (2.03) s
[MEDIDO] bass 1.0 s, treble cut 5000 Hz: RT60 60 Hz 1.06 (predicted 1.01), 2 kHz 1.54 (1.55), 8 kHz 0.74 (0.67) s
[MEDIDO] bandwidth 8 kHz at 1000 Hz: wet -0.00 dB vs off (two 4th-order passes predict -0.00 dB)
[MEDIDO] bandwidth 8 kHz at 8000 Hz: wet -6.02 dB vs off (two 4th-order passes predict -6.02 dB)
[MEDIDO] bandwidth 8 kHz at 16000 Hz: wet -76.34 dB vs off (two 4th-order passes predict -76.34 dB)
[MEDIDO] 12 bits: max distance to the 2^-11 grid 0 steps (31663 non-zero samples)
[MEDIDO] predelay 50 ms: first wet sample at 59.23 ms
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] 20 s bass and mid decay, controls at maximum, 30 s full-scale noise: output peak 5.93, finite 1
[MEDIDO] tail L/R correlation 0.026; worst 20 ms kurtosis after 150 ms 4.22 (Gaussian 3); width 0 max L-R 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (14 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (14 assertions in 6 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
largehall,44100,121.8,0.537
room,44100,127.6,0.563
largehall,48000,95.5,0.459
room,48000,126.3,0.606
largehall,96000,98.1,0.942
room,96000,107.1,1.029
largehall,192000,101.3,1.945
room,192000,159.8,3.068
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
