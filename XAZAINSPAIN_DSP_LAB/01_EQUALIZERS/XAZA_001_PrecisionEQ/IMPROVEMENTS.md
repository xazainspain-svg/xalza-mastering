# IMPROVEMENTS — XAZA PRECISION EQ

Formato: problema · origen · evidencia · alternativa · implementación · prueba · resultado · compromiso.

## I-1 Desviación residual de campanas estrechas cerca de Nyquist (ABIERTO, reducido)
- **Problema:** un biquad de latencia cero no puede reproducir exactamente un prototipo analógico por encima de ~0,3·fs.
- **Evidencia (MEDIDO):** Bell +12 dB Q1 @ 16 kHz: 1,00 dB (48 k) / 1,29 dB (44,1 k) frente a 6,05 / 7,85 dB del bilineal.
- **Alternativas:** modo "Natural" con sobremuestreo 2x (latencia de filtros de remuestreo) o fase lineal (I-3).
- **Compromiso actual:** latencia cero.

## I-2 Clics por pasos de coeficientes (RESUELTO)
- **Evidencia (MEDIDO):** con coeficientes por pasos de 16 muestras, salto 0→+12 dB dejaba energía a −74 dB del tono (líneas a múltiplos de fs/16).
- **Implementación:** interpolación lineal de coeficientes muestra a muestra dentro de cada paso de rejilla.
- **Resultado:** −115 dB (TEST_REPORT §3). **Compromiso:** ~5 sumas/multiplicaciones extra por sección y muestra mientras hay automatización.

## I-3 Modo de fase lineal (PENDIENTE)
- **Necesidad:** mastering con ajustes de M/S o cortes pronunciados sin rotación de fase.
- **Plan:** FIR por muestreo en frecuencia de la magnitud analógica (sin cramping), construida en un hilo de trabajo,
  convolución particionada uniforme (FFT del Core), latencia fija informada al host, prueba de igualdad curva/medida y de pre-eco.
- **Estado:** no implementado en 1.0.0.
