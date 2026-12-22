# Test report — XAZA Easy Maximizer 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO.

Criterios: latencia 240 @48k y copia bit a bit con Loudness 0; ganancia ±0,01 dB de 0,15 dB/%; pico ≤ techo·(1+1e-6) en los 5 estilos; Wide medio +15 / lado +18 ±0,01 dB; De-ess baja ≥ 3 dB un 7 kHz más fuerte que el grave, grave ±0,1 dB, inactivo ±0,05 dB si los agudos están por debajo; |y + delta − u_d| < 1e-5; bloques 512/37 idénticos.

## Tests (Catch2)
```
latency 240 samples @48k, bit-exact delayed copy: yes
loudness 25 %: 1 kHz -30 dBFS -> -26.250 dBFS (expected -26.250)
loudness 50 %: 1 kHz -30 dBFS -> -22.500 dBFS (expected -22.500)
loudness 100 %: 1 kHz -30 dBFS -> -15.000 dBFS (expected -15.000)
style 0 ceiling -0.3: peak -0.300000 dBFS
style 0 ceiling -3.0: peak -3.000000 dBFS
style 1 ceiling -0.3: peak -0.300000 dBFS
style 1 ceiling -3.0: peak -3.000000 dBFS
style 2 ceiling -0.3: peak -0.300000 dBFS
style 2 ceiling -3.0: peak -3.000000 dBFS
style 3 ceiling -0.3: peak -0.300000 dBFS
style 3 ceiling -3.0: peak -3.000000 dBFS
style 4 ceiling -0.3: peak -0.300000 dBFS
style 4 ceiling -3.0: peak -3.000000 dBFS
Wide, loudness 100 %: mid gain +15.000 dB, side gain +18.000 dB (expected +15 / +18)
7 kHz: transparent -14.00, de-ess -17.26 dBFS; 200 Hz: -20.000 / -20.001 dBFS
7 kHz 12 dB under the bass: de-ess output -26.000 dBFS (input -26)
max |y + delta - delayed input| 1.79e-07; block 512 vs 37 max diff 0
===============================================================================
All tests passed (22 assertions in 6 test cases)

```

## ASan + UBSan (Debug -O1)
All tests passed (22 assertions in 6 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
static,44100,91.3,0.402
static,48000,90.6,0.435
static,96000,92.3,0.886
static,192000,90.4,1.735
automated,44100,121.8,0.537
automated,48000,121.4,0.583
automated,96000,119.8,1.150
automated,192000,118.3,2.271
```

## pluginval
VST3, --strictness-level 10, 4 ejecuciones: 4/4 SUCCESS (EXIT 0).

## Pendiente
- Prueba en DAW Windows/macOS del usuario (NO VERIFICADO).
