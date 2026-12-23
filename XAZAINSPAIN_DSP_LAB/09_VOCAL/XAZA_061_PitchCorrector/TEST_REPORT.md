# Test report — XAZA Pitch Corrector 2.0.0
Linux x64, GCC, Release, 2026-12-22. Todo MEDIDO.

## Causa del mal funcionamiento de 1.1.0
El detector saltaba de octava (error > 10 st, % de marcos sonoros): voz masculina 10,5, Low Male 4,7, femenina 11,4, con aire 8,4, grave 3,6, soprano 0,1–0,2. En 2.0: ≤ 0,08 en todas, también en Live. Referencia: pyworld; las voces son una toma real y sus transformaciones.

## Voz masculina real (fa# menor, tipo Alto/Tenor)
dev = distancia a la nota de la escala más cercana; dHNR = cambio de armonicidad (dB); 5-14k = cambio de brillo (dB); level sd = variación de nivel (dB). fast = Retune 0; tr = transposición.

1.1.0
```
orig sustained frames 2496 HNR 24.8
natural  dev  27.6ct <10ct  23% dHNR -0.27 (p10 -1.9) | 0.2-5k LSD 2.51 5-14k mean -1.78 | level sd 0.61 p1 -1.5 p99 +2.2 vloss 0
medium   dev  15.2ct <10ct  47% dHNR -0.44 (p10 -4.2) | 0.2-5k LSD 3.24 5-14k mean -1.81 | level sd 0.74 p1 -1.7 p99 +2.1 vloss 0
fast     dev   4.9ct <10ct  92% dHNR +0.06 (p10 -5.0) | 0.2-5k LSD 3.51 5-14k mean -1.80 | level sd 0.73 p1 -1.8 p99 +2.0 vloss 0
hard     dev   5.4ct <10ct  90% dHNR -0.21 (p10 -6.4) | 0.2-5k LSD 3.52 5-14k mean -1.79 | level sd 0.78 p1 -1.9 p99 +2.2 vloss 0
tr3      dev  14.9ct <10ct  53% dHNR -0.24 (p10 -6.4) | 0.2-5k LSD 4.66 5-14k mean -1.77 | level sd 1.18 p1 -4.4 p99 +1.3 vloss 1
trm4     dev  14.7ct <10ct  52% dHNR -2.23 (p10 -8.4) | 0.2-5k LSD 4.09 5-14k mean -1.73 | level sd 0.80 p1 -2.9 p99 +1.3 vloss 5
trm12    dev  14.8ct <10ct  51% dHNR -3.79 (p10 -9.6) | 0.2-5k LSD 3.85 5-14k mean -1.61 | level sd 1.05 p1 -3.6 p99 +1.7 vloss 3
```
2.0.0
```
orig sustained frames 2496 HNR 24.8
natural  dev  29.4ct <10ct  20% dHNR +0.13 (p10 -1.0) | 0.2-5k LSD 2.06 5-14k mean -0.01 | level sd 0.37 p1 -1.1 p99 +0.9 vloss 0
medium   dev  14.6ct <10ct  46% dHNR +0.17 (p10 -1.5) | 0.2-5k LSD 3.50 5-14k mean -0.03 | level sd 0.39 p1 -1.0 p99 +1.1 vloss 0
fast     dev   3.0ct <10ct  96% dHNR +1.00 (p10 -0.3) | 0.2-5k LSD 3.95 5-14k mean -0.00 | level sd 0.41 p1 -1.2 p99 +1.0 vloss 0
hard     dev   3.0ct <10ct  96% dHNR +1.00 (p10 -0.3) | 0.2-5k LSD 3.95 5-14k mean -0.00 | level sd 0.41 p1 -1.2 p99 +1.0 vloss 0
tr3      dev  11.9ct <10ct  58% dHNR +1.52 (p10 -0.7) | 0.2-5k LSD 4.74 5-14k mean +0.25 | level sd 0.72 p1 -2.0 p99 +2.0 vloss 0
trm4     dev  11.6ct <10ct  59% dHNR -0.22 (p10 -2.9) | 0.2-5k LSD 4.36 5-14k mean +0.01 | level sd 0.66 p1 -2.1 p99 +1.5 vloss 0
trm12    dev  10.7ct <10ct  63% dHNR -2.67 (p10 -6.1) | 0.2-5k LSD 4.52 5-14k mean -0.11 | level sd 0.95 p1 -3.1 p99 +2.0 vloss 0
```
2.0.0 Live
```
orig sustained frames 2496 HNR 24.8
natural  dev  29.2ct <10ct  20% dHNR +0.15 (p10 -0.9) | 0.2-5k LSD 2.06 5-14k mean +0.02 | level sd 0.53 p1 -1.3 p99 +1.4 vloss 0
medium   dev  14.7ct <10ct  47% dHNR +0.16 (p10 -1.5) | 0.2-5k LSD 3.48 5-14k mean -0.00 | level sd 0.56 p1 -1.3 p99 +1.2 vloss 0
fast     dev   3.0ct <10ct  96% dHNR +0.85 (p10 -0.4) | 0.2-5k LSD 3.96 5-14k mean +0.00 | level sd 0.54 p1 -1.4 p99 +1.4 vloss 0
hard     dev   3.0ct <10ct  96% dHNR +0.85 (p10 -0.4) | 0.2-5k LSD 3.96 5-14k mean +0.00 | level sd 0.54 p1 -1.4 p99 +1.4 vloss 0
tr3      dev  12.8ct <10ct  54% dHNR +1.05 (p10 -1.6) | 0.2-5k LSD 4.81 5-14k mean +0.28 | level sd 0.83 p1 -2.5 p99 +2.1 vloss 0
trm4     dev  12.3ct <10ct  57% dHNR -0.93 (p10 -3.7) | 0.2-5k LSD 4.36 5-14k mean +0.02 | level sd 0.94 p1 -2.8 p99 +2.0 vloss 0
trm12    dev  11.3ct <10ct  62% dHNR -2.53 (p10 -6.3) | 0.2-5k LSD 4.95 5-14k mean -0.03 | level sd 1.84 p1 -7.3 p99 +4.3 vloss 0
```

## Tests (Catch2), 2.3.0
```
detector worst error: voice 0.021 ct, sine 0.021 ct
input +35 ct from A4 -> output +0.08 ct, level -0.01 dB
input -40 ct from A4 -> output +0.08 ct, level -0.00 dB
input +18 ct from A4 -> output +0.08 ct, level -0.00 dB
+40 ct input, 60 ms after onset: retune 0 ms 0.1 ct, 100 ms 12.7 ct; 100 ms settles to 0.09 ct
transpose +12 st: error +0.07 ct, level +0.00 dB
transpose +7 st: error +0.02 ct, level +0.00 dB
transpose -5 st: error +0.01 ct, level +0.01 dB
transpose -12 st: error +0.00 ct, level +0.01 dB
formant envelope vs ideal (1 = exact), pitch +7 st: lock 0.965, unlocked 1.005, +4 st 1.000, throat 125 % 1.000
latency Alto/Tenor @48k 1200 samples; noise vs delayed input -300.0 dB
in-tune A4 voice, chromatic: wet vs delayed dry -300.0 dB
hard tune, glide 425-455 Hz held on A4: worst 0.16 ct
MIDI target exact, held E4: A4 input -> 329.63 Hz (E4 329.63)
created vibrato 50 ct at 5 Hz: measured -49.6 .. 49.7 ct
block 480 vs 37 max diff 0; extreme settings: finite 1, peak 3.9 dBFS
live, Soprano: latency 0.5 ms, error +0.02 ct
live, Alto / Tenor: latency 0.5 ms, error +0.02 ct
live, Low Male: latency 0.5 ms, error +0.02 ct
live, Instrument: latency 0.5 ms, error +0.02 ct
live, Bass Instrument: latency 0.5 ms, error +0.02 ct
live: latency 24 samples, uncorrected vs input 0, blocks 480 vs 37 0, sharpest corner in 0.006 out 0.006, held note +0.01 ct; +5 st: latency 396, +0.02 ct
+40 ct corrected: above 8 kHz -0.32 dB, level -0.10 .. +0.06 dB
key detection: 24 of 24 keys
harmony Double       A4 in C major -> 437.62 Hz (440.00, -9.4 ct), level +3.02 dB re lead (hard left: +3 dB)
harmony 3rd above    A4 in C major -> 520.45 Hz (523.25, -9.3 ct), level +3.01 dB re lead (hard left: +3 dB)
harmony 4th above    A4 in C major -> 584.19 Hz (587.33, -9.3 ct), level +3.01 dB re lead (hard left: +3 dB)
harmony 5th above    A4 in C major -> 655.75 Hz (659.26, -9.2 ct), level +3.01 dB re lead (hard left: +3 dB)
harmony Octave above A4 in C major -> 875.36 Hz (880.00, -9.2 ct), level +3.02 dB re lead (hard left: +3 dB)
harmony 3rd below    A4 in C major -> 347.35 Hz (349.23, -9.3 ct), level +3.03 dB re lead (hard left: +3 dB)
harmony 4th below    A4 in C major -> 327.85 Hz (329.63, -9.3 ct), level +3.01 dB re lead (hard left: +3 dB)
harmony 6th below    A4 in C major -> 260.21 Hz (261.63, -9.4 ct), level +3.01 dB re lead (hard left: +3 dB)
harmony Octave below A4 in C major -> 218.82 Hz (220.00, -9.3 ct), level +3.02 dB re lead (hard left: +3 dB)
===============================================================================
All tests passed (1713 assertions in 16 test cases)
```

## Live con la voz real (Hard Tune + Classic, La mayor)
2.2.0: retardo real mediana 8,5 ms, 78 % de marcos a < 10 ct. 2.3.0: 3,1 ms (p90 5,5), 69 %; armonicidad igual que la entrada (0,0 dB).

## ASan + UBSan
16 casos, 1713 comprobaciones, sin errores.

## Armonías con la voz real (2.1.0, La mayor, 3.ª + 5.ª arriba a −6 dB)
Tercera entre 2,5 y 4,5 st el 88 % de los marcos con tono; coros −3,1 dB respecto a la voz; CPU 3,7 % con dos voces (1,3 % sin ellas) @44,1 kHz.

## Benchmark
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
correct,44100,527.2,2.325
correct,48000,509.5,2.445
correct,96000,460.9,4.424
correct,192000,475.2,9.124
correct+transpose5,44100,667.7,2.944
correct+transpose5,48000,687.2,3.299
correct+transpose5,96000,607.3,5.830
correct+transpose5,192000,617.0,11.847
```

## pluginval
VST3 Linux, --strictness-level 10, en serie con interfaz: 3/3 SUCCESS (2.3.0).

## Pendiente
- Prueba en el DAW del usuario (NO VERIFICADO).
