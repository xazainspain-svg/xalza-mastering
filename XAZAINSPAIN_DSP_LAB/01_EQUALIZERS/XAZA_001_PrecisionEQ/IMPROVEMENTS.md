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

## I-4 Supresión de resonancias adaptativa (HECHO en 1.2)
- **Petición (2026-12-21):** bandas dinámicas "tipo Soothe".
- **Hecho en 1.1:** modo dinámico por banda (umbral/ratio/ataque/release/rango), latencia 0.
- **Pendiente:** detección automática de resonancias en el rango de la banda (análisis espectral STFT, ganancia por
  bin suavizada en tiempo/frecuencia). Exige latencia (~20 ms) y es un proyecto de investigación (catálogo 021);
  ubicación (dentro del EQ o plugin aparte) a decidir por el usuario.
- **Decisión del usuario (2026-12-21):** dentro de Precision EQ. **Hecho en 1.2:** modo Resonance por banda (ALGORITHM.md §3b).
- **Abierto:** resolución en graves (fs/N ≈ 47 Hz); cambiar de modo cambia la latencia (los hosts la reajustan; mejor
  con transporte parado); posible modo de latencia fija para quien automatice el interruptor.

## I-6 Seguimiento de armónicos (HECHO en 1.3, mejoras abiertas)
- **Petición (2026-12-21):** "tracking de armónicos" como en un EQ comercial de referencia (inspiración funcional).
- **Hecho:** YIN causal, bandas = f0 × armónico (TEST_REPORT §3d).
- **Abierto:** rango fijo 40–1500 Hz (sin parámetros de rango); entrada de detección = programa (sin sidechain);
  material polifónico da un tono poco fiable (YIN es monofónico, INFERIDO del método); precisión 3,5–5,7 cents por
  encima de 800 Hz; la banda llega ~25 ms tarde en notas rápidas (sin anticipación).

## I-5 Coste del modo dinámico con muchas bandas (ABIERTO, menor)
- **Evidencia (MEDIDO):** 24 campanas dinámicas = 3,15 % de un núcleo a 48 kHz (rediseño "matched" por banda cada 16 muestras).
- **Alternativa:** tabla de coeficientes por ganancia o rediseño cada 32 muestras para bandas dinámicas.
