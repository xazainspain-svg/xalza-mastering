# Test report — XAZA Dense Reverb 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO (respuesta al impulso; RT60 por integración de Schroeder en bandas RBJ).

Criterios: RT60 1 kHz ±10 % del control; bandas (60 Hz, 1 kHz, 12 kHz, filtro de 4.º orden) ±25 % de rt60At; primera temprana ±2 muestras del modelo y ≥ 20 fuentes; predelay = 50 ms + línea más corta (+8 muestras de pasa-todo); Mix 0 exacto; estabilidad; correlación de cola < 0,2; curtosis < 4,5; Width 0 mono exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] space 0 decay 0.8 s: RT60 @1 kHz 0.81 s (+1.3 %), predicted 0.80 s
[MEDIDO] space 0 decay 2.5 s: RT60 @1 kHz 2.59 s (+3.7 %), predicted 2.50 s
[MEDIDO] space 0 decay 6.0 s: RT60 @1 kHz 6.18 s (+3.0 %), predicted 6.00 s
[MEDIDO] space 1 decay 0.8 s: RT60 @1 kHz 0.82 s (+2.0 %), predicted 0.80 s
[MEDIDO] space 1 decay 2.5 s: RT60 @1 kHz 2.52 s (+0.9 %), predicted 2.50 s
[MEDIDO] space 1 decay 6.0 s: RT60 @1 kHz 6.11 s (+1.9 %), predicted 6.00 s
[MEDIDO] space 2 decay 0.8 s: RT60 @1 kHz 0.80 s (+0.2 %), predicted 0.80 s
[MEDIDO] space 2 decay 2.5 s: RT60 @1 kHz 2.52 s (+0.6 %), predicted 2.50 s
[MEDIDO] space 2 decay 6.0 s: RT60 @1 kHz 6.04 s (+0.7 %), predicted 6.00 s
[MEDIDO] space 3 decay 0.8 s: RT60 @1 kHz 0.80 s (+0.4 %), predicted 0.80 s
[MEDIDO] space 3 decay 2.5 s: RT60 @1 kHz 2.55 s (+2.0 %), predicted 2.50 s
[MEDIDO] space 3 decay 6.0 s: RT60 @1 kHz 6.21 s (+3.5 %), predicted 6.00 s
[MEDIDO] low x2.0 high x0.5: RT60 60 Hz 3.72 (predicted 3.81), 1 kHz 2.06 (2.01), 12 kHz 1.20 (1.20) s
[MEDIDO] low x0.5 high x1.0: RT60 60 Hz 1.13 (predicted 1.03), 1 kHz 1.97 (1.88), 12 kHz 1.98 (1.97) s
[MEDIDO] Hall early: 22 image sources, first at 1.46 ms (model 1.48 ms), last 186.0 ms
[MEDIDO] predelay 50 ms: first late sample at 3894 (81.12 ms = predelay + shortest line 31 ms)
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] 20 s decay, 30 s full-scale noise: output peak 2.74, finite 1
[MEDIDO] tail L/R correlation -0.005; worst 20 ms kurtosis after 80 ms 3.39 (Gaussian 3); width 0 max L-R 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (13 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (13 assertions in 6 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
studio,44100,310.0,1.367
cathedral,44100,312.5,1.378
studio,48000,359.3,1.725
cathedral,48000,525.7,2.524
studio,96000,346.4,3.326
cathedral,96000,422.1,4.052
studio,192000,501.0,9.620
cathedral,192000,464.9,8.926
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
