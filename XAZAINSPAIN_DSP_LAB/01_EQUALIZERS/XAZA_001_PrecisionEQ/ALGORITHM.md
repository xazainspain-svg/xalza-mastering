# ALGORITHM — XAZA PRECISION EQ

Código: `DSP/PrecisionEqEngine.h` (sin framework) + `00_CORE/include/xazadsp/MatchedFilter.h` (XazaDSP Core 1.1).

## 1. Diseño de filtros
Cada banda es un prototipo analógico normalizado H(s) = (n2 s² + n1 s + n0)/(d2 s² + d1 s + d0):
- Bell (Q proporcional), Low/High Shelf (RBJ analógico), Low/High Cut (Butterworth de orden 1–16 en secciones), Tilt (1er orden, 0 dB en fc).
- **Matched (2º orden):** polos z = exp(s_k·ω0) (invarianza al impulso, siempre estables); |B(e^jω)|² = B0φ0 + B1φ1 + B2φ2
  con φ1 = sin²(ω/2), φ0 = 1−φ1, φ2 = 4φ0φ1. B0 y B1 fijan la magnitud analógica en DC y Nyquist; B2 la fija en la
  frecuencia de ajuste ωm = min(ω0, 0,8π). El numerador se factoriza en fase mínima.
- Paso alto: se conserva el doble cero en DC (b = k·[1, −2, 1]) y se ajusta la ganancia en ωm.
- Cortes de campana: inversa exacta de la campana de realce (realce y corte iguales se anulan a 0 dB).
- 1er orden: polo por invarianza al impulso, ceros ajustados en DC y Nyquist.
- Notch: bilineal con pre-warping (nulo exacto en fc).
- Si un ajuste está mal condicionado se usa el bilineal RBJ (nunca ocurrió en las 200×8 bandas aleatorias de la prueba de estabilidad).

## 2. Procesado
- Secciones biquad TDF-II en doble precisión, una cadena por banda y canal; M/S: M=(L+R)/2, S=(L−R)/2, L=M+S, R=M−S.
- Rejilla fija de 16 muestras: frecuencia (log), ganancia (dB) y Q (log) se suavizan 20 ms por pasos de rejilla; los
  coeficientes se rediseñan en cada paso y se **interpolan linealmente muestra a muestra** dentro del paso.
  La salida no depende del tamaño de bloque del host (prueba bit a bit).
- Cambios discretos (on/off, tipo, pendiente, ruta): fundido de la banda a 0 (15 ms, mezcla seco/filtrado), cambio,
  reinicio de estados y fundido de vuelta.
- Banda a 0 dB: sección identidad, se omite el cálculo → transparencia bit a bit.
- Salida: ganancia suavizada 50 ms (output + auto gain).

## 3. Modo dinámico (por banda, 1.1)
- Detector: la señal que entra en la banda pasa por un filtro de detección (pasa banda con la Q de la banda en Bell,
  paso bajo/alto 2.º orden en fc para Low/High Shelf, banda completa en Tilt); potencia con constante de 10 ms;
  nivel = 10·log10(2·potencia) (un seno lee su pico). Estéreo enlazado (máximo de L y R); Mid/Side/L/R detectan su propio camino.
- Computador: rodilla suave 6 dB, Δ = (nivel − umbral)·(1 − 1/ratio), limitado a |Range|, signo de Range.
- Suavizado de Δ en la rejilla de 16 muestras: ataque si |Δ| crece, release si decrece; se asienta exactamente en 0
  (por debajo del umbral la banda dinámica es idéntica bit a bit a la estática).
- Ganancia efectiva = ganancia estática suavizada + Δ → rediseño de coeficientes con interpolación por muestra (§2).
- Retardo de control: una celda de rejilla (16 muestras, 0,33 ms a 48 kHz). Feed-forward, latencia 0.

## 4. Auto gain (estimación estática)
Compensación = −10·log10( Σ w(f)·|H(f)|² / Σ w(f) ), 120 frecuencias log entre 20 Hz y 20 kHz (peso igual por
octava = ruido rosa), w = |K(f)|² (ponderación K de BS.1770). Media de los caminos izquierdo y derecho; las bandas
Side no cuentan (supone programa mayoritariamente centrado — INFERIDO). Error medido con ruido rosa ≤ 0,13 LU. No incluye el movimiento dinámico.

## 5. Curva en pantalla
`responseDb()` evalúa los coeficientes digitales exactos (los mismos que procesa el audio) → curva = respuesta real.
