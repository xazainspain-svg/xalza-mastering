# Algoritmo — XAZA Pitch Corrector 2.2
- **Detector** (PitchDetector): diferencia cuadrática normalizada (NSDF) sobre copia a ~11 kHz; hasta 6 candidatos por marco y camino de mínimo coste en el tiempo (Viterbi) con coste de salto de octava y de sonoridad; adelanto de 3 marcos en Studio, 0 en Live; refinado a tasa completa. Un análisis cada 2,5 ms.
- **Tonalidad** (KeyDetector): histograma de notas sostenidas contra perfiles de Krumhansl; olvida en ~1 min.
- **Control** (Controller): la nota objetivo se decide por el centro de la nota, no por el tono instantáneo, para que el vibrato no la haga saltar; cambia al instante solo si el tono pasa claramente a otra nota; tras huecos < 150 ms retoma la anterior. Humanize pasa de corregir el tono instantáneo a corregir el centro. Retune = constante de tiempo; el arranque de nota parte ya corregido. Los saltos > 0,6 octavas dentro de una nota se confirman con 4 estimaciones.
- **Classic**: sin la regla del centro ni la memoria tras huecos: en cada análisis, la nota permitida más cercana al tono de ese instante. Flex no actúa.
- **Afinado ≤ 1 st** (TuneEngine): puntero de lectura continuo con sinc de 32 puntos (7 cortes antialias) y empalmes de un periodo buscados por parecido de onda.
- **Transpose / Formant**: recolocación síncrona con el tono, envolvente bloqueada o desplazada, nivel igualado.
- **Armonías** (Shifter): cada voz recoloca los periodos de la entrada a la nota de la escala más cercana al intervalo pedido sobre la nota objetivo; al cambiar de nota el intervalo se desliza en ~20 ms. Llegan 13 y 21 ms después de la voz, con desafinación lenta (~5 ct), formantes algo distintos y consonantes a 0,35. No cambian la voz principal ni la latencia.
- **Latencia** fija por tipo de voz: 2 periodos máximos en Studio (con mínimo para el adelanto); 0,62 periodos + 24 muestras en Live.
- Sin reservas de memoria tras prepare.
