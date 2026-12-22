# Test report — XAZA Vocal Aligner 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO con voz sintética (sílabas armónicas con formantes, consonantes de ruido, vibrato ±15 cents).

Criterios: ataques tras alinear media < 10 ms y máx. < 20 ms, finales media < 15 ms y máx. < 30 ms; afinación < 15 cents; tomas idénticas, Alignment 0 % y transporte parado < −200 dB respecto a la entrada retardada; retraso constante ±1 ms; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] onset error before 76.0 ms -> after mean 5.4 ms max 14.0 ms; end error mean 2.6 ms max 6.0 ms; map mean 80.3 max 150.0 ms
[MEDIDO] pitch change through alignment: max 8.42 cents
[MEDIDO] identical takes: map max 0.00 ms, residual -300.0 dB; amount 0: -300.0 dB; transport stopped: -300.0 dB
[MEDIDO] constant 80 ms late dub: residual lag 0.00 ms
[MEDIDO] blocks 480 vs 37: max difference 0
===============================================================================
All tests passed (16 assertions in 4 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (16 assertions in 4 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
playback_shifting,44100,234.4,1.034
playback_shifting,48000,210.8,1.012
playback_shifting,96000,117.4,1.127
playback_shifting,192000,82.1,1.577
dtw_3min_250ms,-,-,13 ms (offset frames 18020)
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW Windows/macOS del usuario con voces reales y sidechain (NO VERIFICADO).
