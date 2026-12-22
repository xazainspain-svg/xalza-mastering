# TEST REPORT — XAZA Knee Clip 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK
Criterios: copia exacta con Mix 0; |A' − f| < 1e-6 y |f| ≤ techo; desviación bajo el codo < 0,01 dB; Guard On: pico ≤ techo; knee 0 H3 < −100 y knee 100 % > −60 dBc bajo el techo; simétrico H2 < −100, Asym 100 % > −40 dBc; Colour 0 H3 < −100, +6 > −60 dBc; alias < −90 dBc (Guard Off, knee 50 %, +12; el resto se informa); bloques 512/37 idénticos.
Salida literal:
```
Randomness seeded to: 1024304955
[neutral] latency 63 samples @48k
[curves] worst |A' - f| = 2.77e-10
[linear] worst deviation from +6 dB: 0.0023 dB
[ceiling] guard on  knee 0 %: 1 kHz 0 dBFS +18 into -6 dBFS ceiling -> sample peak -6.0000 dBFS
[ceiling] guard on  knee 100 %: 1 kHz 0 dBFS +18 into -6 dBFS ceiling -> sample peak -6.0000 dBFS
[ceiling] guard off knee 0 %: 1 kHz 0 dBFS +18 into -6 dBFS ceiling -> sample peak -4.5932 dBFS
[ceiling] guard off knee 100 %: 1 kHz 0 dBFS +18 into -6 dBFS ceiling -> sample peak -4.7145 dBFS
[ceiling] 1 kHz -1 dBFS, ceiling 0: H3 knee 0 -146.9 dBc, knee 100 % -30.2 dBc
[asym] H2: symmetric -217.9 dBc, asym 100 % -18.4 dBc
[colour] 6 kHz -3 dBFS H3: colour 0 -144.8 dBc, colour +6 -19.0 dBc
[alias] guard off knee 50 % input +12: worst alias below 20 kHz -97.2 dBc
[alias] guard off knee 50 % input +24: worst alias below 20 kHz -84.4 dBc
[alias] guard off knee 0 % input +12: worst alias below 20 kHz -81.6 dBc
[alias] guard off knee 0 % input +24: worst alias below 20 kHz -83.7 dBc
[alias] guard on  knee 50 % input +12: worst alias below 20 kHz -22.9 dBc
[alias] guard on  knee 50 % input +24: worst alias below 20 kHz -20.7 dBc
[alias] guard on  knee 0 % input +12: worst alias below 20 kHz -22.7 dBc
[alias] guard on  knee 0 % input +24: worst alias below 20 kHz -20.7 dBc
===============================================================================
All tests passed (72513 assertions in 8 test cases)

```
(Muchas aserciones porque la copia exacta y los bloques se comprueban muestra a muestra.)

## ASan + UBSan (Debug -O1)
Mismos 8 casos: `All tests passed (72513 assertions in 8 test cases)`, sin errores del sanitizador.

## CPU (Benchmarks/knc_bench, bloques de 256, estéreo)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
asym_colour,44100,839.7,3.703
asym_colour,48000,867.9,4.166
asym_colour,96000,356.9,3.426
asym_colour,192000,271.0,5.203
automated,44100,854.8,3.770
automated,48000,853.7,4.098
automated,96000,360.6,3.462
automated,192000,268.7,5.159
```

## pluginval (nivel 10, VST3, Linux, Xvfb)
4 ejecuciones en paralelo: 4/4 `SUCCESS` (código 0).
