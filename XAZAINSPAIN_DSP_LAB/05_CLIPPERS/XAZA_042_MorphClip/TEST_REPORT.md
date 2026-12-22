# TEST REPORT — XAZA Morph Clip 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK
Criterios: copia exacta con Mix 0 (Stereo y M/S); |A' − f| < 1e-6 y |s| ≤ 1; señal baja ±0,01 dB; H9 crece con Morph; M/S mono = Stereo y solo lado → |L+R| < 1e-6; Delta < 1e-5; alias < −85 dBc (Morph 50 %, +12; el resto se informa); bloques 512/37 idénticos.
Salida literal:
```
Randomness seeded to: 3804264013
[neutral] latency 63 samples @48k
[curves] worst |A' - f| = 7.18e-10
[linear] worst deviation 0.0008 dB
[morph] 1 kHz -6 dBFS drive +12: H3 -15.5 / -14.0 / -12.9, H9 -53.5 / -39.3 / -32.9 dBc (morph 0 / 50 / 100 %)
[ms] mono: max |stereo - M/S| 0.00e+00; pure side: max |L + R| 0.00e+00
[delta] max |y - g x_d - delta| 5.63e-08
[alias] morph 50 % drive +12: worst alias below 20 kHz -87.3 dBc
[alias] morph 50 % drive +24: worst alias below 20 kHz -98.6 dBc
[alias] morph 0 % drive +12: worst alias below 20 kHz -138.7 dBc
[alias] morph 0 % drive +24: worst alias below 20 kHz -87.5 dBc
[alias] morph 100 % drive +12: worst alias below 20 kHz -81.6 dBc
[alias] morph 100 % drive +24: worst alias below 20 kHz -83.7 dBc
===============================================================================
All tests passed (113296 assertions in 8 test cases)

```

## ASan + UBSan (Debug -O1)
Mismos 8 casos: `All tests passed (113296 assertions in 8 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/mph_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
stereo,44100,1044.7,4.607
stereo,48000,1036.2,4.974
stereo,96000,484.4,4.650
stereo,192000,314.4,6.036
midside,44100,1029.7,4.541
midside,48000,1035.6,4.971
midside,96000,458.9,4.406
midside,192000,279.6,5.367
automated,44100,1034.8,4.563
automated,48000,1032.8,4.957
automated,96000,459.5,4.411
automated,192000,283.3,5.439
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones en paralelo: 4/4 `SUCCESS` (código 0).
