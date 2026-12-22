# TEST REPORT — XAZA Transient Shaper 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 8/8 OK, 23 aserciones
Señal: golpes cada 500 ms (1 kHz + 3,1 kHz, inicio instantáneo, decaimiento τ = 80 ms), pico −6 dBFS. Salida literal:
```
[attack] +100 %: first 5 ms +11.33 dB, 150-300 ms +0.00 dB | -100 %: first 5 ms -11.35 dB, 150-300 ms +0.00 dB
[sustain] +100 %: first 3 ms +0.00 dB, 100-300 ms +10.42 dB | -100 %: 100-300 ms -9.87 dB
[sustain] onset peak after a boosted tail: +0.0000 dB vs input
[level] max difference of the applied gain between -36 and -6 dBFS: 0.0008 dB
[range] range 6 dB: max applied gain +6.000 dB | steady tone with attack/sustain +100 %: +0.000 dB
[mix] delta vs (processed - dry): max error 1.19e-07
All tests passed (23 assertions in 8 test cases)
```
| Prueba | Criterio | Resultado |
|---|---|---|
| Neutro | bit a bit | idéntico |
| Attack +100 / −100 % | primeros 5 ms > +3 / < −3 dB; 150–300 ms ±0,5 dB | +11,33 / −11,35 dB; +0,00 dB |
| Sustain +100 / −100 % | 100–300 ms > +3 / < −3 dB; inicio ±1 dB; pico del inicio siguiente ≤ +0,01 dB | +10,42 / −9,87 dB; +0,00; +0,0000 dB |
| Independencia del nivel (−36 / −6 dBFS) | ganancia ±0,05 dB | 0,0008 dB |
| Range 6 dB / tono estable | ganancia ≤ 6 dB; estable ±0,3 dB | +6,000; +0,000 dB |
| Mix 0 / Delta | seco exacto; delta = procesado − seco | exacto; 1,2e-7 |
| Bloques 1 / 37 / 512 / 4096 | idéntico | OK |
| NaN/inf, mono | finita; mono neutro exacto | OK |

## Envolventes (Benchmarks/results/hit_envelopes.csv, RMS de 1 ms)
Attack +100 %: el primer ms pasa de −11,9 a −0,6 dBFS (Range 12). Con Attack positivo los picos pueden superar 0 dBFS: documentado en README.

## Sanitizers
ASan + UBSan (GCC, -O1): 8/8 pruebas, sin errores.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/cpu_benchmark.csv; estéreo, bloques de 256)
0,48 % @44,1, 0,54 % @48, 1,05 % @96, 2,05 % @192 kHz de un núcleo.

## No verificado
- Prueba en DAW Windows/macOS (pendiente del usuario).
