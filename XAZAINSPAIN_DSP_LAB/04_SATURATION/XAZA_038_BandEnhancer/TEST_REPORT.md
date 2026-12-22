# TEST REPORT — XAZA Band Enhancer 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 7/7 OK
Criterios: copia exacta bit a bit; |A' − f| < 1e-6; respuesta ≤ 0,02 dB; H3 del grave > −40 dBc e IMD en 5,2 kHz < −70 dBc; Soft H2 < −100 y H3 > −50, Rectify H2 > −40 dBc; alias < −90 dBc con drive +12 (+24 se informa); bloques 512/37 idénticos.
Salida literal:
```
Randomness seeded to: 2047687622
[curves] worst |A' - f| = 7.92e-10
[response] worst deviation = 0.0060 dB
[selective] H3 of 100 Hz = -18.0 dBc, IMD 5.2 kHz = -89.1 dBc
[modes] Soft H2 -235.5 H3 -19.5 dBc, Rectify H2 -12.9 dBc
[alias] drive +12: worst alias -106.4 dBc
[alias] drive +24: worst alias -68.9 dBc
===============================================================================
All tests passed (69882 assertions in 7 test cases)

```
(El número de aserciones es alto porque las comparaciones bit a bit se hacen muestra a muestra.)

## ASan + UBSan (Debug -O1)
Mismos 7 casos: `All tests passed`, sin errores del sanitizador (código de salida 0).

## CPU (Benchmarks/bde_bench, bloques de 256, estéreo, 5 bandas activas)
```
config,sample_rate,ns_per_stereo_frame,percent_of_one_core
five_bands,44100,2548.1,11.236
five_bands,48000,2724.7,13.079
five_bands,96000,1290.9,12.393
five_bands,192000,1340.3,25.734
automated,44100,2479.3,10.933
automated,48000,2519.0,12.091
automated,96000,1276.7,12.257
automated,192000,1413.3,27.135
```
Con 8x a 48 kHz se midió 22,1 % (por eso 4x; ver RESEARCH.md).

## pluginval (nivel 10, VST3, Linux, Xvfb)
- Binario final (interfaz 1120×580): 4 ejecuciones, 4/4 `SUCCESS` (código 0).
- Binario anterior (mismo DSP, interfaz 960×540): 10 ejecuciones, 9 `SUCCESS` y 1 corte (código 139) al empezar "Fuzz parameters" con la máquina cargada (4 pluginval + compilación). No reproducido después. Registrado como K-023 (mismo patrón que K-019/K-020).
