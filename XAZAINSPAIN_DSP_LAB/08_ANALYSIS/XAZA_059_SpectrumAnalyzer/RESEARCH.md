# RESEARCH — XAZA Spectrum Analyzer

- Ventana Hann y estimador de dos bins: resultado clásico de análisis espectral (Harris 1978, "On the use of windows for harmonic analysis with the DFT"; estimador de relación de amplitudes para Hann). **CONFIRMADO** aquí por medida: error de nivel < 0,001 dB y de frecuencia < 0,01 bin en los casos del test.
- Pendiente de presentación de 3 dB/oct para que el rosa se vea plano: consecuencia directa de que el rosa tiene potencia constante por octava y la FFT bins de ancho constante. **CONFIRMADO** (medido, ±0,13 dB).
- 4,5 dB/oct por defecto: práctica habitual en analizadores de mezcla para que una mezcla típica se vea aproximadamente plana. **INFERIDO** (no hay norma; elegible de 0 a 6).
- Analizadores comerciales de referencia funcional (curva promediada, pico, suavizado, pendiente): solo inspiración de funciones; no se ha copiado código, aspecto ni presets.
