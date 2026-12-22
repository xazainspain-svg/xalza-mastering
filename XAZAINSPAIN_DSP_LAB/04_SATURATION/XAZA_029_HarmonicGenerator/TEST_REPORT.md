# TEST REPORT — XAZA Harmonic Generator 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK, 9 aserciones
Salida literal:
```
Randomness seeded to: 3317517161
latency 63 samples @48k; all off: bit-exact delayed copy
drive  0.0, H2 alone -12.0 dBc: measured  -12.000
drive  0.0, H2 alone -30.0 dBc: measured  -30.000
drive  0.0, H2 alone -50.0 dBc: measured  -50.000
drive  0.0, H3 alone -12.0 dBc: measured  -12.000
drive  0.0, H3 alone -30.0 dBc: measured  -30.000
drive  0.0, H3 alone -50.0 dBc: measured  -50.000
drive  0.0, H4 alone -12.0 dBc: measured  -12.000
drive  0.0, H4 alone -30.0 dBc: measured  -30.000
drive  0.0, H4 alone -50.0 dBc: measured  -50.000
drive  0.0, H5 alone -12.0 dBc: measured  -12.001
drive  0.0, H5 alone -30.0 dBc: measured  -30.000
drive  0.0, H5 alone -50.0 dBc: measured  -50.000
drive  0.0, set -20/-30/-40/-50: measured -17.077 (pred -17.077) -26.478 (pred -26.478) -40.000 (pred -40.000) -50.000 (pred -50.000); fundamental -1.035 dB (formula -1.035)
drive 12.0, H2 alone -12.0 dBc: measured  -12.000
drive 12.0, H2 alone -30.0 dBc: measured  -30.000
drive 12.0, H2 alone -50.0 dBc: measured  -50.000
drive 12.0, H3 alone -12.0 dBc: measured  -12.000
drive 12.0, H3 alone -30.0 dBc: measured  -30.000
drive 12.0, H3 alone -50.0 dBc: measured  -50.000
drive 12.0, H4 alone -12.0 dBc: measured  -12.000
drive 12.0, H4 alone -30.0 dBc: measured  -30.000
drive 12.0, H4 alone -50.0 dBc: measured  -50.000
drive 12.0, H5 alone -12.0 dBc: measured  -12.001
drive 12.0, H5 alone -30.0 dBc: measured  -30.000
drive 12.0, H5 alone -50.0 dBc: measured  -50.000
drive 12.0, set -20/-30/-40/-50: measured -17.077 (pred -17.077) -26.478 (pred -26.478) -40.000 (pred -40.000) -50.000 (pred -50.000); fundamental -1.035 dB (formula -1.035)
H2 alone, input 10 dB lower: harmonic -20.000 dB (want -20)
H3 alone, input 10 dB lower: harmonic -30.000 dB (want -30)
H4 alone, input 10 dB lower: harmonic -40.000 dB (want -40)
H5 alone, input 10 dB lower: harmonic -50.000 dB (want -50)
15 kHz tone, all harmonics -20 dBc: largest alias -121.2 dBc
mix 50%: H2 -26.02 dBc (want about -26.0)
route Side: max |(L+R) out - (L+R) in| 4.88e-08; side H2 -32.78 dBc
focus HP 1 kHz: 100 Hz tone H2 -102.3 dBc; 5 kHz tone H2 -20.1 dBc
blocks 512 / 1 / 37 / 256: identical
===============================================================================
All tests passed (9 assertions in 7 test cases)
```
Criterios: neutro bit a bit (retrasado); armónicos y fundamental < 0,1 dB de lo ajustado / predicho; ley de nivel < 0,05 dB; alias < −100 dBc; mix 50 % −26,02 ± 0,1 dB; Side: |ΔL+R| < 10⁻⁶; foco: 100 Hz < −55 dBc, 5 kHz > −21 dBc; bloques idénticos.

## ASan + UBSan
Mismas pruebas con `-O1 -fsanitize=address,undefined`: 7/7, sin informes.

## Render (Benchmarks/hgn_render)
`results/harmonics.csv`: espectro de 1 kHz en la referencia y nivel de H2/H3 frente al nivel de entrada; gráfica `Documentation/harmonics.png`.

## CPU (Benchmarks/hgn_bench, results/bench.csv)
Estéreo, bloques de 256, 4x.
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
all_harmonics,44100,275.4,1.214
all_harmonics,48000,272.1,1.306
all_harmonics,96000,189.5,1.819
all_harmonics,192000,252.0,4.838
automated,44100,259.2,1.143
automated,48000,258.4,1.240
automated,96000,196.9,1.890
automated,192000,270.0,5.185
```

## pluginval
`pluginval --strictness-level 10` sobre el VST3 Linux: 4 pasadas, 4 SUCCESS.

## Pendiente
Prueba en DAW (K-001). Windows/macOS: compilación en CI.
