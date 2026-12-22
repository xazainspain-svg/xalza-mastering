# Test report — XAZA Multiband Clip 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

## Tests (Catch2)
```
Randomness seeded to: 497179102
[curves] worst |A' - f| = 1.78e-10
[linear] latency 63 samples @48k; worst deviation from +6 dB: 0.0127 dB
[bands] low band clipped: H3 of 60 Hz -11.0 dBc, IMD around 5 kHz -143.6 dBc
[ceiling] high band ceiling -12: 100 Hz -20.000 dBFS (in -20.000), 6 kHz -9.93 dBFS (in -6.02)
[final] input +12, three tones: sample peak final off 8.87 dBFS, on (ceiling -3) -2.52 dBFS
[alias] final clip off, knee 50 %: worst alias below 20 kHz -97.2 dBc
[alias] final clip off, knee 30 %: worst alias below 20 kHz -91.2 dBc
[alias] final clip off, knee 0 %: worst alias below 20 kHz -81.6 dBc
[alias] final clip on , knee 50 %: worst alias below 20 kHz -79.3 dBc
[alias] final clip on , knee 30 %: worst alias below 20 kHz -71.3 dBc
[alias] final clip on , knee 0 %: worst alias below 20 kHz -77.5 dBc
===============================================================================
All tests passed (33195 assertions in 7 test cases)

```

## ASan + UBSan (Debug -O1)
```
All tests passed (33195 assertions in 7 test cases)

```
Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
three_bands,44100,1455.8,6.419
three_bands,48000,1493.7,7.170
three_bands,96000,656.3,6.300
three_bands,192000,434.7,8.346
automated,44100,1443.1,6.364
automated,48000,1404.1,6.740
automated,96000,630.3,6.051
automated,192000,413.6,7.940
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
