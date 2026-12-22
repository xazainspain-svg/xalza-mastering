# Test report — XAZA Classic Reverb 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO (respuesta al impulso; RT60 por integración de Schroeder, T20×3, en bandas RBJ).

Criterios: RT60 1 kHz ±12 % del control; Bass Mult: 80 Hz ±25 %, 4 kHz ±10 %; High Cut 3 kHz: RT60 8 kHz < mitad del de 500 Hz; predelay en [50, 65] ms; Mix 0 exacto; estabilidad; correlación de cola < 0,2; curtosis < 4,5; Width 0 mono exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] mode 0 decay 0.8 s: RT60 @1 kHz 0.80 s (-0.5 %)
[MEDIDO] mode 0 decay 2.5 s: RT60 @1 kHz 2.45 s (-2.1 %)
[MEDIDO] mode 0 decay 6.0 s: RT60 @1 kHz 5.92 s (-1.3 %)
[MEDIDO] mode 1 decay 0.8 s: RT60 @1 kHz 0.81 s (+0.8 %)
[MEDIDO] mode 1 decay 2.5 s: RT60 @1 kHz 2.47 s (-1.1 %)
[MEDIDO] mode 1 decay 6.0 s: RT60 @1 kHz 5.95 s (-0.8 %)
[MEDIDO] mode 2 decay 0.8 s: RT60 @1 kHz 0.79 s (-1.1 %)
[MEDIDO] mode 2 decay 2.5 s: RT60 @1 kHz 2.47 s (-1.0 %)
[MEDIDO] mode 2 decay 6.0 s: RT60 @1 kHz 5.92 s (-1.3 %)
[MEDIDO] mode 3 decay 0.8 s: RT60 @1 kHz 0.81 s (+0.7 %)
[MEDIDO] mode 3 decay 2.5 s: RT60 @1 kHz 2.46 s (-1.8 %)
[MEDIDO] mode 3 decay 6.0 s: RT60 @1 kHz 5.99 s (-0.2 %)
[MEDIDO] mode 4 decay 0.8 s: RT60 @1 kHz 0.78 s (-2.6 %)
[MEDIDO] mode 4 decay 2.5 s: RT60 @1 kHz 2.46 s (-1.7 %)
[MEDIDO] mode 4 decay 6.0 s: RT60 @1 kHz 5.90 s (-1.7 %)
[MEDIDO] bass mult 0.5: RT60 80 Hz 1.20 s (target 1.00), 4 kHz 1.89 s (target 2.00)
[MEDIDO] bass mult 1.0: RT60 80 Hz 2.07 s (target 2.00), 4 kHz 1.96 s (target 2.00)
[MEDIDO] bass mult 2.0: RT60 80 Hz 3.81 s (target 4.00), 4 kHz 2.02 s (target 2.00)
[MEDIDO] high cut 3 kHz: RT60 500 Hz 2.63 s, 8 kHz 1.19 s
[MEDIDO] predelay 50 ms: first wet sample at 2979 (62.06 ms)
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] 20 s decay, 30 s full-scale noise: output peak 2.17, finite 1
[MEDIDO] tail L/R correlation 0.006; worst 20 ms kurtosis after 150 ms 3.42 (Gaussian 3); width 0 max L-R 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (13 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (13 assertions in 6 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
hall,44100,335.0,1.477
plate,44100,296.1,1.306
hall,48000,274.0,1.315
plate,48000,271.0,1.301
hall,96000,273.0,2.621
plate,96000,280.7,2.695
hall,192000,304.4,5.844
plate,192000,274.3,5.266
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
