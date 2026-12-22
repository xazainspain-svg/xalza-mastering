# Test report — XAZA Detune Widener 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: tono de cada voz ±0,5 cents; retardo a 0 cents exacto a la muestra y ganancia ±1e-4; nivel medio de las voces con ruido blanco ±1,2 dB y oscilación en 50 ms < 2,5 dB; Focus ±0,2 dB del paso alto previsto; correlación L/R < 0,5; Width 0 mono exacto; Mix 0 exacto; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] detune 5 cents: L 1002.89 Hz (+5.00 cents), R 997.12 Hz (-4.99 cents)
[MEDIDO] detune 15 cents: L 1008.70 Hz (+15.00 cents), R 991.37 Hz (-15.01 cents)
[MEDIDO] detune 30 cents: L 1017.48 Hz (+30.00 cents), R 982.82 Hz (-30.00 cents)
[MEDIDO] delay 0 ms: impulse at sample 481 (model 481 = 10.0 ms + 1), peak 1.00000
[MEDIDO] delay 12 ms: impulse at sample 1057 (model 1057 = 22.0 ms + 1), peak 1.00000
[MEDIDO] delay 30 ms: impulse at sample 1921 (model 1921 = 40.0 ms + 1), peak 1.00000
[MEDIDO] style 0, noise: mean voice level -0.90 dB, 50 ms windows -1.23..-0.62 dB
[MEDIDO] style 1, noise: mean voice level -0.90 dB, 50 ms windows -1.28..-0.53 dB
[MEDIDO] style 2, noise: mean voice level -0.90 dB, 50 ms windows -1.28..-0.52 dB
[MEDIDO] focus 200 Hz, 50 Hz: voices -24.10 dB (predicted -24.10)
[MEDIDO] focus 200 Hz, 150 Hz: voices -6.19 dB (predicted -6.19)
[MEDIDO] focus 200 Hz, 1000 Hz: voices -0.01 dB (predicted -0.01)
[MEDIDO] mono noise in: voice L/R correlation -0.001; width 0 max L-R 0
[MEDIDO] mix 0: max difference to input 0
[MEDIDO] blocks 480 vs 37: max difference 0
All tests passed (23 assertions in 5 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (23 assertions in 5 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
fixed,44100,161.9,0.714
spread,44100,302.6,1.335
fixed,48000,160.5,0.770
spread,48000,300.5,1.443
fixed,96000,158.7,1.523
spread,96000,301.5,2.894
fixed,192000,161.0,3.092
spread,192000,303.7,5.830
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW y escucha (NO VERIFICADO).
