# ALGORITMO — XAZA Bus Comp

1. **Detector.** Por muestra: s_c = entrada (FF) o salida anterior antes del makeup (FB), opcionalmente con pasa-altos de 2.º orden (Butterworth). Nivel = 20·log10(max(|s_L|, |s_R|)) (enlace total).
2. **Curva.** G(L) con rodilla suave fija de 4 dB (Core `compressorGainDb`). En FB el estado estable cumple L_out = L_in + G(L_out); por encima de la rodilla la pendiente es 1/(2 − 1/R).
3. **Balística (dB).** y ← G + a·(y − G), a = exp(−1/(τ·fs)), τ = ataque si G < y, si no release.
   Auto: rápido (ataque elegido, release 150 ms) y lento (ataque 0,5 s, release 1,5 s); ganancia = min(rápido, lento).
4. **Salida.** y = x + Mix·(x·10^(g/20)·makeup − x). Threshold, Makeup y Mix con rampas de 20 ms.
5. **Medidores.** Pico de entrada (punto de la curva), pico de salida, reducción mínima del bloque; la aguja integra 300 ms en la interfaz.
