# Test report — XAZA Zero Clip 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: semibandas rizado < 1e-6 dB y rechazo < −90 dB; Off latencia 0 y bit a bit bajo el techo; modos 2x/4x/8x planos < 0,001 dB 20 Hz–20 kHz y latencia comunicada = retardo a 1 kHz ± 0,5; Off pico ≤ techo; alias decreciente Off > 2x > 4x > 8x a 15 kHz; |y − delta − mix0| < 1e-5; Gain Match ±0,001 dB; bloques 512/37 idénticos y cambios de modo sin valores no finitos.

## Tests (Catch2)
```
[halfband] stage 0 (10 coefs, transition 0.0417): passband ripple 1.18e-12 dB, stopband -125.7 dB
[halfband] stage 1 (6 coefs, transition 0.1400): passband ripple 3.35e-12 dB, stopband -121.1 dB
[halfband] stage 2 (4 coefs, transition 0.1900): passband ripple 8.51e-10 dB, stopband -97.1 dB
[linear] 2x: magnitude 20 Hz-20 kHz within 0.0000 dB; group delay 100 Hz 3.94, 1 kHz 3.95, 10 kHz 5.00 samples @48k; reported latency 4
[linear] 4x: magnitude 20 Hz-20 kHz within 0.0000 dB; group delay 100 Hz 5.46, 1 kHz 5.47, 10 kHz 6.59 samples @48k; reported latency 5
[linear] 8x: magnitude 20 Hz-20 kHz within 0.0000 dB; group delay 100 Hz 5.99, 1 kHz 6.00, 10 kHz 7.12 samples @48k; reported latency 6
[ceiling] hard  1 kHz +18 into -6 dBFS: sample peak Off -6.0000, 2x -3.217, 4x -3.292, 8x -3.309 dBFS
[ceiling] cubic 1 kHz +18 into -6 dBFS: sample peak Off -6.0000, 2x -3.494, 4x -3.451, 8x -3.447 dBFS
[ceiling] tanh  1 kHz +18 into -6 dBFS: sample peak Off -6.0000, 2x -3.834, 4x -3.789, 8x -3.785 dBFS
[ceiling] alg   1 kHz +18 into -6 dBFS: sample peak Off -6.0173, 2x -4.325, 4x -4.274, 8x -4.270 dBFS
[alias] hard  worst alias below 20 kHz, 15 kHz: Off -13.2, 2x -36.1, 4x -45.3, 8x -56.4 dBc; 5 kHz: Off -32.0, 2x -62.7, 4x -57.7, 8x -80.0 dBc
[alias] tanh  worst alias below 20 kHz, 15 kHz: Off -15.5, 2x -40.9, 4x -78.6, 8x -133.7 dBc; 5 kHz: Off -40.9, 2x -157.9, 4x -158.3, 8x -155.6 dBc
[delta] Off: |y - delta - (mix 0)| max 5.96e-08
[delta] 4x: |y - delta - (mix 0)| max 1.19e-07
[delta] gain match +12 at -40 dBFS -> -40.0000 dBFS
All tests passed (108746 assertions in 6 test cases)
```

## ASan + UBSan (Debug -O1)
```
All tests passed (108746 assertions in 6 test cases)

```
Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
off,44100,76.1,0.336
off,48000,76.2,0.366
off,96000,76.3,0.733
off,192000,75.6,1.452
os2x,44100,207.8,0.916
os2x,48000,208.1,0.999
os2x,96000,208.7,2.004
os2x,192000,209.1,4.015
os4x,44100,409.6,1.806
os4x,48000,393.8,1.890
os4x,96000,296.5,2.847
os4x,192000,287.1,5.512
os8x,44100,529.3,2.334
os8x,48000,521.7,2.504
os8x,96000,526.4,5.054
os8x,192000,551.7,10.592
automated,44100,302.0,1.332
automated,48000,287.1,1.378
automated,96000,288.7,2.772
automated,192000,308.3,5.919
```

## pluginval
VST3, --strictness-level 10: 4/4 SUCCESS; tras cambiar solo el texto del combo, 1/1 más.

## Pendiente
- Prueba en DAW Windows/macOS del usuario, incluido el cambio de latencia al cambiar Oversampling (NO VERIFICADO).
