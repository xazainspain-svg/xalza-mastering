# TEST REPORT — XAZA Stereo Widener 1.0.0

Entorno: Linux x64, GCC, Intel Xeon 2,1 GHz (contenedor). Todo es **MEDIDO**.

## Pruebas del motor (Tests/EngineTests.cpp) — 5/5 OK
Salida literal:
```
neutral mode 0: max error 0
neutral mode 1: max error 0
mono sum: worst error relative to peak 7.52e-08 (-142.5 dB)
Haas   : decorrelated band power / mid power = 0.8190
Haas    amount   0 %: correlation +1.0000 (theory +1.0000), meter +1.0000
Haas    amount  25 %: correlation +0.9026 (theory +0.9026), meter +0.9023
Haas    amount  50 %: correlation +0.6601 (theory +0.6601), meter +0.6593
Haas    amount  75 %: correlation +0.3692 (theory +0.3692), meter +0.3680
Haas    amount 100 %: correlation +0.0995 (theory +0.0995), meter +0.0981
Diffuse: decorrelated band power / mid power = 0.8187
Diffuse amount   0 %: correlation +1.0000 (theory +1.0000), meter +1.0000
Diffuse amount  25 %: correlation +0.9035 (theory +0.9026), meter +0.9035
Diffuse amount  50 %: correlation +0.6621 (theory +0.6602), meter +0.6621
Diffuse amount  75 %: correlation +0.3710 (theory +0.3694), meter +0.3710
Diffuse amount 100 %: correlation +0.1002 (theory +0.0997), meter +0.1003
mono tone    40 Hz, Low Cut 300 Hz, amount 100 %: side/mid -70.0 dB
mono tone    80 Hz, Low Cut 300 Hz, amount 100 %: side/mid -46.0 dB
mono tone  1000 Hz, Low Cut 300 Hz, amount 100 %: side/mid -0.1 dB
mono tone  4000 Hz, Low Cut 300 Hz, amount 100 %: side/mid -0.0 dB
mode 0 block 1: max difference 0
mode 0 block 37: max difference 0
mode 0 block 4096: max difference 0
mode 1 block 1: max difference 0
mode 1 block 37: max difference 0
mode 1 block 4096: max difference 0
All tests passed (43233 assertions in 5 test cases)

```
| Prueba | Criterio | Resultado |
|---|---|---|
| Amount 0, Width 100 % (2 modos) | salida = entrada | error 0 |
| Suma mono (2 modos × Amount 30/100 % × Width 0/100/200 %) | error < 1e-6 del pico | 7,52e-8 (−142,5 dB) |
| Correlación vs Amount | decreciente y ±0,05 de (1 − a²ρ)/(1 + a²ρ) | coincide a ±0,002 |
| Low Cut 300 Hz | lado/centro < −30 dB bajo 100 Hz; > −6 dB desde 1 kHz | −70,0 / −46,0; −0,1 / −0,0 dB |
| Bloques 1 / 37 / 4096 vs 512 (2 modos) | idéntico | 0 |
| Mono / NaN-inf | paso exacto; finito | OK |

## Render (Benchmarks/results/channel_coloration.csv, Documentation/channel_coloration.png)
Un canal solo frente a la entrada (ruido blanco mono, tercios): bajo el corte ±0,07 dB; en la banda, +0,5…+1,8 dB a 50 % y +1,6…+4,0 dB a 100 % (suma de potencia decorrelacionada). La suma L+R no cambia (prueba anterior).

## Sanitizers
ASan + UBSan (GCC, -O1): 5/5, sin informes.

## pluginval 1.0.4
Nivel 10, Linux, Xvfb, con pruebas de interfaz: **SUCCESS**.

## CPU (Benchmarks/results/wide_bench.csv; estéreo, bloques de 256)
0,16 % @44,1, 0,18 % @48, 0,36 % @96, 0,69 % @192 kHz de un núcleo.

## No verificado
- Escucha y prueba en DAW (pendiente del usuario). Cambiar Diffuse Size salta las longitudes de los pasa-todo sin fundido (posible clic al moverlo, no medido).
