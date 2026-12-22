# Algoritmo (XAZA Multiband Saturator 1.0.0)
Todo en `DSP/MultibandSaturatorEngine.h` (C++20, sin JUCE, sin asignación en el hilo de audio), sobre XazaDSP Core.

1. **División**: árbol Linkwitz-Riley de 4.º orden (`MultibandSplitter` del Core) con allpass de compensación en las bandas bajas: la suma de bandas es un allpass (magnitud plana). Los cruces se ordenan y separan ≥ 1/3 de octava; al automatizarlos se mueven en dominio logarítmico con τ ≈ 30 ms por sub-bloque de 32 muestras sin reiniciar el estado de los filtros.
2. **Por banda** (sub-bloques de 32 muestras):
   - Sobremuestreo polifásico Kaiser-sinc del Core (128 tomas por fase ≤ 48 kHz; fase lineal, latencia entera taps−1 idéntica para 2x/4x/8x).
   - u = g·x + b, con g = drive y b = 0,5·Even; y = ADAA1(f)(u) − f(b). ADAA de primer orden (Parker et al., DAFx-16) con su ecualizador de caída; el retardo de 1,5 muestras se compensa en el decimador (downShift).
   - Level Comp: y /= g·f′(b) (pendiente de pequeña señal en el punto de trabajo) → ganancia unidad para señales pequeñas. Las señales grandes salen más bajas: es compresión real de la curva, no igualación de loudness.
   - Decimación, bloqueador de DC de 2 Hz (la asimetría genera DC), mezcla con la banda limpia retrasada la misma latencia, trim y ganancia de solo/on (rampas de 20 ms).
   - Una banda apagada sin rampa pendiente no ejecuta el sobremuestreo; al volver se reinicia desde silencio bajo la rampa de mezcla.
3. **Suma** de bandas; Mix global contra la suma de bandas limpias (mismo allpass, sin filtrado en peine); Delta = procesada − limpia; Output.

Curvas (todas con antiderivada cerrada en `Waveshaper.h`): Soft = tanh, Warm = x − 4x³/27 (|x| < 1,5), Smooth = x/√(1+x²), Knee = lineal hasta 0,7 con rodilla cuadrática hasta 1,3, Hard = recorte en ±1.
