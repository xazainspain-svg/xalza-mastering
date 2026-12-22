# Test report — XAZA Design Reverb 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: RT realizado por línea en los centros de octava ±2 %; ganancia de bucle ≤ −0,0499 dB a cualquier frecuencia; RT60 medido (Schroeder T20, banda RBJ Q 1,4 aplicada dos veces) ±10 % de la previsión de banda. La previsión de banda suma, para cada frecuencia, la energía ponderada por la respuesta de la banda de medida y que decae con RT(f); hace falta porque una banda de octava promedia una curva que cambia rápido (p. ej. medios ×3: la curva a 500 Hz es 1,95 s pero la banda mide 2,37 s previstos / 2,40 s medidos). Freeze ±1 dB en 9 s; extremos finitos y pico < 20; mix 0 exacto; predelay exacto a la muestra; correlación < 0,2; curtosis < 4,5; Width 0 mono exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] fit: worst realised/target RT at the 10 octave centres (8 lines, 4 curves) 0.001 %; highest loop gain -0.306 dB
[MEDIDO] flat 2 s: 125 Hz 2.03/2.00 (curve 2.00) 250 Hz 2.01/2.00 (curve 2.00) 500 Hz 2.05/2.00 (curve 2.00) 1000 Hz 2.01/2.00 (curve 2.00) 2000 Hz 2.02/2.00 (curve 2.00) 4000 Hz 2.04/2.00 (curve 2.00) 8000 Hz 2.07/2.00 (curve 2.00) s (measured/band prediction)
[MEDIDO] bass x2.5 / treble x0.3: 125 Hz 3.16/3.10 (curve 3.12) 250 Hz 2.49/2.41 (curve 2.36) 500 Hz 1.77/1.80 (curve 1.77) 1000 Hz 1.44/1.47 (curve 1.47) 2000 Hz 1.19/1.20 (curve 1.20) 4000 Hz 0.86/0.87 (curve 0.82) 8000 Hz 0.62/0.60 (curve 0.57) s (measured/band prediction)
[MEDIDO] mid x3 @1 kHz: 125 Hz 1.02/1.09 (curve 1.01) 250 Hz 1.56/1.53 (curve 1.16) 500 Hz 2.40/2.37 (curve 1.95) 1000 Hz 2.88/2.88 (curve 3.00) 2000 Hz 2.10/2.16 (curve 1.95) 4000 Hz 1.27/1.26 (curve 1.16) 8000 Hz 1.06/1.02 (curve 1.01) s (measured/band prediction)
[MEDIDO] 6 s, bass x0.5, treble x0.25: 125 Hz 4.47/4.24 (curve 3.98) 250 Hz 5.14/5.10 (curve 4.98) 500 Hz 5.77/5.61 (curve 5.61) 1000 Hz 5.76/5.64 (curve 5.69) 2000 Hz 5.23/5.15 (curve 5.20) 4000 Hz 4.09/4.03 (curve 3.91) 8000 Hz 2.73/2.66 (curve 2.47) s (measured/band prediction)
[MEDIDO] worst RT60 deviation from the band prediction 5.9 %
[MEDIDO] freeze: tail energy 1-2 s 3798, 10-11 s 3695 (change -0.12 dB)
[MEDIDO] RT up to 80 s (all multipliers x4 on 20 s), size max, 30 s full-scale noise: peak 4.81, finite 1
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] predelay 50 ms, diffusion 0: first wet sample 4366 (predelay + diffusers + shortest line = 4366 samples, 90.96 ms)
[MEDIDO] tail L/R correlation 0.027; worst 20 ms kurtosis after 150 ms 3.41 (Gaussian 3); width 0 max L-R 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (12 assertions in 4 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (12 assertions in 4 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
small,44100,576.6,2.543
large,44100,574.9,2.535
small,48000,575.5,2.763
large,48000,574.2,2.756
small,96000,576.2,5.532
large,96000,581.1,5.579
small,192000,575.7,11.054
large,192000,584.9,11.231
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
