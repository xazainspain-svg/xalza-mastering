# TEST REPORT — XAZA Spectrum Analyzer 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 6/6 OK
Salida literal:
```
capture: 4096 samples, max difference 0
N  4096  f   750.000 Hz: readout   750.000 Hz -6.021 dB, bin max -6.021 dB (expected -6.021)
N  4096  f   754.336 Hz: readout   754.336 Hz -6.021 dB, bin max -6.794 dB (expected -6.021)
N  4096  f  1000.000 Hz: readout  1000.000 Hz -6.021 dB, bin max -6.648 dB (expected -6.021)
N  4096  f  1005.859 Hz: readout  1005.859 Hz -6.021 dB, bin max -6.176 dB (expected -6.021)
N  4096  f 15002.930 Hz: readout 15002.930 Hz -6.021 dB, bin max -6.372 dB (expected -6.021)
N  8192  f   375.000 Hz: readout   375.000 Hz -6.021 dB, bin max -6.021 dB (expected -6.021)
N  8192  f   377.168 Hz: readout   377.168 Hz -6.021 dB, bin max -6.794 dB (expected -6.021)
N  8192  f  1000.000 Hz: readout  1000.000 Hz -6.021 dB, bin max -6.648 dB (expected -6.021)
N  8192  f  1002.930 Hz: readout  1002.930 Hz -6.021 dB, bin max -6.176 dB (expected -6.021)
N  8192  f 15001.465 Hz: readout 15001.465 Hz -6.021 dB, bin max -6.372 dB (expected -6.021)
N 16384  f   187.500 Hz: readout   187.500 Hz -6.021 dB, bin max -6.021 dB (expected -6.021)
N 16384  f   188.584 Hz: readout   188.584 Hz -6.021 dB, bin max -6.794 dB (expected -6.021)
N 16384  f  1000.000 Hz: readout  1000.000 Hz -6.021 dB, bin max -6.648 dB (expected -6.021)
N 16384  f  1001.465 Hz: readout  1001.465 Hz -6.021 dB, bin max -6.176 dB (expected -6.021)
N 16384  f 15000.732 Hz: readout 15000.732 Hz -6.021 dB, bin max -6.372 dB (expected -6.021)
N 32768  f    93.750 Hz: readout    93.750 Hz -6.021 dB, bin max -6.021 dB (expected -6.021)
N 32768  f    94.292 Hz: readout    94.292 Hz -6.021 dB, bin max -6.794 dB (expected -6.021)
N 32768  f  1000.000 Hz: readout  1000.000 Hz -6.021 dB, bin max -6.648 dB (expected -6.021)
N 32768  f  1000.732 Hz: readout  1000.732 Hz -6.021 dB, bin max -6.176 dB (expected -6.021)
N 32768  f 15000.366 Hz: readout 15000.366 Hz -6.021 dB, bin max -6.372 dB (expected -6.021)
mode L  : -6.02 dB (expected -6.02)
mode R  : -300.00 dB (expected -200.00)
mode M  : -12.04 dB (expected -12.04)
mode S  : -12.04 dB (expected -12.04)
mode Max: -6.02 dB (expected -6.02)
pink, 1/3 oct, +3 dB/oct, 50 Hz .. 15 kHz: spread 0.21 dB (min -51.39, max -51.18), 256 frames
average 500 ms: steady -6.021 dB; decay over 23 frames (491 ms) -4.262 dB (expected -4.262)
peak hold after the decay: -6.021 dB
push block 1: max curve difference 0 dB
push block 37: max curve difference 0 dB
push block 4096: max curve difference 0 dB
===============================================================================
All tests passed (96 assertions in 6 test cases)

```

## ASan + UBSan
Debug -O1 -fsanitize=address,undefined: 6/6, sin informes.

## Render (Benchmarks/spec_render, results/display_render.csv)
```
pink_slope0_db -62.91..-38.22 spread 24.70
pink_slope3_db -51.41..-51.15 spread 0.26
pink_slope45_db -57.75..-45.56 spread 12.18
tone 1000 Hz: readout 1000.000 Hz, -6.021 dBFS
tone 5030 Hz: readout 5030.000 Hz, -26.021 dBFS
```
(rango 50 Hz–15 kHz, 1/3 oct, curva de largo plazo, ruido rosa ideal)

## CPU (Benchmarks/spec_bench, results/spec_bench.csv)
```
part,sample_rate,fft_size,percent_of_one_core
audio,44100,-,0.017
audio,48000,-,0.016
audio,96000,-,0.033
audio,192000,-,0.062
ui,48000,4096,0.355
ui,48000,8192,0.404
ui,48000,16384,0.450
ui,48000,32768,0.547
```

## pluginval
Nivel 10, Linux, con interfaz (Xvfb): SUCCESS.
