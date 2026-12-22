# Test report — XAZA Monitor Calibrator 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: parser (3 puntos válidos de 7 líneas); sin medición = copia retardada (error < 1e-6), latencias 256 / 2304; sala sintética corregida plana ±0,75 dB 40 Hz–16 kHz; realce limitado a 6 ± 0,2 dB; Safe Gain máximo < 0,1 dB; Tilt ±3 ± 0,2 dB a 125 Hz / 8 kHz; pico de fase mínima < muestra 32; simetría lineal < 1e-6 (redondeo FFT); bloques 512/37 idénticos.

## Tests (Catch2)
```
Randomness seeded to: 3605576283
parsed 3 points: 20 Hz 70.5 dB, 500 Hz 72.0 dB, 1000 Hz 75.0 dB
minimum phase: latency 256 samples, max |y - x delayed| 0
linear phase: latency 2304 samples, max |y - x delayed| 0
minimum phase: measured + correction 40 Hz-16 kHz within +-0.04 dB (worst at 80 Hz); correction at 80 Hz -8.18 dB, 3 kHz 4.77 dB
linear phase: measured + correction 40 Hz-16 kHz within +-0.10 dB (worst at 80 Hz); correction at 80 Hz -8.12 dB, 3 kHz 4.77 dB
-15 dB dip at 200 Hz, max boost 6: correction 6.00 dB; safe gain: max 0.02 dB; tilt -1 dB/oct: 125 Hz +3.01, 1 kHz -0.00, 8 kHz -3.00 dB
minimum phase peak at sample 0; linear phase max asymmetry 2.48e-08; block 512 vs 37 max diff 0
===============================================================================
All tests passed (17 assertions in 5 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (17 assertions in 5 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
minimum,44100,182.0,0.803
minimum,48000,158.2,0.760
minimum,96000,232.5,2.232
minimum,192000,415.9,7.985
linear,44100,184.4,0.813
linear,48000,159.3,0.765
linear,96000,237.2,2.278
linear,192000,428.1,8.220
```

## pluginval
VST3, --strictness-level 10: 15 ejecuciones (4 + 3 en serie + 4 bajo gdb + 4), 11 SUCCESS. Los 4 fallos fueron segfault al abrir en frío con 4 procesos a la vez; gdb sitúa el fallo en el bucle de eventos Linux de pluginval (juce::RunLoop::registerEventHandler, hilo principal), no en el plugin (K-030, misma familia que K-012/K-019). En serie 3/3 SUCCESS.

## Pendiente
- Prueba en DAW Windows/macOS del usuario con una medición real (NO VERIFICADO).
