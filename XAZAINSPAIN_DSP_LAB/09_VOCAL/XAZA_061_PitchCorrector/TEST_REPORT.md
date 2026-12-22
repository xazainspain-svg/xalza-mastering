# Test report — XAZA Pitch Corrector 1.0.0

Linux x64, GCC, Release. Fecha 2026-12-22. Todo MEDIDO con voz sintética (tren glotal por tres formantes) y medidor de periodo independiente (CMNDF en doble precisión).

Criterios: detector < 1 ct (voz) / < 0,5 ct (seno); corrección < 2 ct y nivel ±1 dB; retune 0 < 3 ct a 60 ms y 100 ms > 10 ct, luego < 3 ct; transposición < 3 ct y ±2 dB; formantes ±0,04; latencia 1200 y nulo de ruido < −80 dB; voz afinada < −60 dB; Hard Tune < 3 ct; MIDI < 3 ct; vibrato 50 ± 10 ct; silencio exacto; bloques 480/37 idénticos; ajustes extremos finitos y < +18 dBFS; pista gráfica guardada/restaurada.

## Tests (Catch2)
```
detector worst error: voice 0.009 ct, sine 0.013 ct
input +35 ct from A4 -> output +0.08 ct, level -0.09 dB
input -40 ct from A4 -> output +0.08 ct, level +0.02 dB
input +18 ct from A4 -> output +0.08 ct, level -0.04 dB
+40 ct input, 60 ms after onset: retune 0 ms 0.1 ct, 100 ms 20.3 ct; 100 ms settles to 0.09 ct
transpose +12 st: error +0.08 ct, level -1.86 dB
transpose +7 st: error +0.02 ct, level -1.10 dB
transpose -5 st: error +0.01 ct, level -1.18 dB
transpose -12 st: error +0.01 ct, level -1.20 dB
formant envelope vs ideal (1 = exact), pitch +7 st: lock 1.000, unlocked 1.000, +4 st 1.010, throat 125 % 1.000
latency Alto/Tenor @48k 1200 samples; noise vs delayed input -149.4 dB
in-tune A4 voice, chromatic: wet vs delayed dry -76.6 dB
hard tune, glide 425-455 Hz held on A4: worst 0.27 ct
MIDI target exact, held E4: A4 input -> 329.63 Hz (E4 329.63)
created vibrato 50 ct at 5 Hz: measured -49.4 .. 49.3 ct
block 480 vs 37 max diff 0; extreme settings: finite 1, peak 5.3 dBFS
===============================================================================
All tests passed (39 assertions in 9 test cases)
```

## ASan + UBSan (Debug -O1)
All tests passed (39 assertions in 9 test cases). Sin errores de AddressSanitizer ni UBSan.

## Benchmark (Benchmarks/results/bench.csv)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
correct,44100,521.1,2.298
correct,48000,547.2,2.626
correct,96000,485.2,4.658
correct,192000,547.5,10.512
correct+transpose5,44100,528.6,2.331
correct+transpose5,48000,546.3,2.622
correct+transpose5,96000,485.0,4.656
correct+transpose5,192000,537.4,10.318
```

## pluginval
VST3, --strictness-level 10: en serie 4/4 SUCCESS. Con 4 procesos a la vez, 4 de 8 ejecuciones terminaron con segfault en el bucle de eventos Linux de pluginval mientras crea la instancia (juce::RunLoop::registerEventHandler, hilo principal; gdb), igual que 060 (K-030). 052 pasa 4/4 en las mismas condiciones; causa exacta sin aislar.

## Pendiente
- Prueba en DAW Windows/macOS del usuario con voz real (NO VERIFICADO).
