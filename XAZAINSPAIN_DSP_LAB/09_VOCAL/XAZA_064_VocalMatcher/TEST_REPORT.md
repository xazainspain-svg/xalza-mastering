# Test report — XAZA Vocal Matcher 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO con voz sintética (sílabas con formantes, consonantes de ruido, vibrato ±15 cents).

Criterios: timing como 063; afinación tras igualar media < 8 cents y máx. < 15 cents (antes > 40); nivel por sílaba desviación máx. < 1,5 dB (antes > 4); nulos < −200 dB; retraso constante ±1 ms; bloques 480/37 idénticos.

## Tests (Catch2)
```
[MEDIDO] onset error before 76.0 ms -> after mean 5.6 ms max 14.0 ms; end error mean 2.4 ms max 6.0 ms; map mean 80.3 max 150.0 ms
[MEDIDO] pitch change through alignment: max 7.63 cents
[MEDIDO] pitch vs guide (syllable middles): before 48.5 ct -> after mean 3.5 ct max 10.0 ct; map mean 48.0 ct
[MEDIDO] syllable level vs guide, max deviation from the mean: before 6.35 dB -> after 0.14 dB
[MEDIDO] identical takes: map max 0.00 ms, residual -300.0 dB; amount 0: -300.0 dB; transport stopped: -300.0 dB
[MEDIDO] constant 80 ms late dub: residual lag 0.00 ms
[MEDIDO] blocks 480 vs 37: max difference 0
===============================================================================
All tests passed (24 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (24 assertions in 6 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
playback_time_pitch_level,44100,572.0,2.523
playback_time_pitch_level,48000,516.8,2.481
playback_time_pitch_level,96000,303.8,2.917
playback_time_pitch_level,192000,202.8,3.894
dtw_3min_250ms,-,-,25 ms (offset frames 18020)
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW Windows/macOS con voces reales (NO VERIFICADO).
