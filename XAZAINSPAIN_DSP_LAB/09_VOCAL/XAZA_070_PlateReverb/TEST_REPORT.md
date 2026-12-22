# Test report — XAZA Plate Reverb 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO (respuesta al impulso; RT60 por integración de Schroeder en bandas RBJ).

Criterios: RT60 1 kHz ±10 % del control; bandas 60 Hz / 1 kHz / 12 kHz (4.º orden) ±25 % de rt60At; primera muestra en [predelay, predelay + 6 ms] y envolvente a −6 dB antes de predelay + 40 ms; Mix 0 exacto; estabilidad (pico < 8); correlación de cola < 0,2; curtosis < 4,5 desde 50 ms; Width 0 mono exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] plate 0 decay 0.6 s: RT60 @1 kHz 0.65 s (+7.6 %)
[MEDIDO] plate 0 decay 2.0 s: RT60 @1 kHz 2.12 s (+6.2 %)
[MEDIDO] plate 0 decay 5.0 s: RT60 @1 kHz 5.23 s (+4.6 %)
[MEDIDO] plate 1 decay 0.6 s: RT60 @1 kHz 0.65 s (+7.9 %)
[MEDIDO] plate 1 decay 2.0 s: RT60 @1 kHz 2.08 s (+4.2 %)
[MEDIDO] plate 1 decay 5.0 s: RT60 @1 kHz 5.17 s (+3.4 %)
[MEDIDO] bass x1.5 damping x0.3: RT60 60 Hz 2.95 (predicted 2.94), 1 kHz 2.14 (2.01), 12 kHz 1.04 (0.95) s
[MEDIDO] bass x0.5 damping x1.0: RT60 60 Hz 1.07 (predicted 1.06), 1 kHz 2.11 (1.91), 12 kHz 2.09 (1.98) s
[MEDIDO] predelay 50 ms: first sample at 52.96 ms; envelope within 6 dB of its peak at 70.0 ms
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] 8 s decay (bass x1.5, controls at maximum), 30 s full-scale noise: output peak 4.19, finite 1
[MEDIDO] tail L/R correlation -0.002; worst 20 ms kurtosis after 50 ms 3.97 (Gaussian 3); width 0 max L-R 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (12 assertions in 5 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (12 assertions in 5 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
large,44100,70.7,0.312
small,44100,72.5,0.320
large,48000,81.6,0.392
small,48000,127.0,0.609
large,96000,95.8,0.920
small,96000,74.6,0.716
large,192000,70.3,1.350
small,192000,67.2,1.290
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
