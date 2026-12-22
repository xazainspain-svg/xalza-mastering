# Test report — XAZA Audio Repair 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO con señales sintéticas (programa: 3 tonos armónicos con envolvente lenta, 6 armónicos cada uno).

Criterios: todo apagado < −200 dB y bloques 480/37 idénticos (con todo activo); de-click mejora > 25 dB y 0 falsos positivos; de-clip mejora > 10 dB; de-hum < −30 dB con tonos < 0,2 dB; de-noise aprendido suelo −15 dB, tonos < 1 dB, error −6 dB; adaptativo suelo −10 dB, error −1 dB, tonos < 1,5 dB.

## Tests (Catch2)
```
[MEDIDO] all off: residual -300.0 dB; all on, blocks 480 vs 37: max difference 0
[MEDIDO] de-click: 30 clicks, 30 regions repaired; error -22.9 dB -> -53.4 dB; clean programme: 0 repairs, residual -300.0 dB
[MEDIDO] de-clip at -1.9 dB below peak (59 samples clipped, 8 runs redrawn): error -39.4 dB -> -59.9 dB
[MEDIDO] de-hum 50 Hz x6: hum change worst -37.1 dB; programme tones change max 0.019 dB
[MEDIDO] de-noise (20 dB reduction): noise floor -40.0 -> -58.5 dBFS; programme tones change max 0.05 dB; error vs clean -17.6 -> -25.2 dB
[MEDIDO] adaptive de-noise: noise floor -40.0 -> -51.0 dBFS; error vs clean during music -18.3 -> -20.3 dB; tones change max 0.99 dB
All tests passed (15 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (15 assertions in 6 test cases). Sin errores.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
all_modules,44100,905.0,3.991
denoise_only,44100,539.1,2.377
all_modules,48000,905.4,4.346
denoise_only,48000,527.1,2.530
all_modules,96000,1036.1,9.947
denoise_only,96000,600.4,5.764
all_modules,192000,1280.2,24.579
denoise_only,192000,578.0,11.098
```

## pluginval
VST3, --strictness-level 10: SUCCESS en proceso separado y en proceso.

## Pendiente
- Prueba en DAW Windows/macOS con grabaciones reales (NO VERIFICADO).
