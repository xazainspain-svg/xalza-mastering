# Algoritmo — XAZA Vocal Matcher

- **Captura**: como 063 (16 bandas, 100 marcos/s en tiempo del host) más afinación de guía y doblaje: YIN sobre la señal diezmada a ~12 kHz (media de bloque), ventana 30 ms, 70–1000 Hz, umbral 0,15, silencio < −60 dBFS.
- **Timing**: DTW con banda ±Max Shift (igual que 063).
- **Afinación**: para cada marco de la guía, diferencia guía − doblaje alineado (st), plegada a ±6 st (errores de octava), mediana de 5, huecos sin tono rellenados con el vecino más cercano. Parte lenta = triángulo de ~170 ms; parte fina = 30 ms; mapa = lenta + Detail·(fina − lenta).
- **Nivel**: nivel de banda ancha de guía y doblaje alineado relativo a su media en zonas con señal (> −30 dB del pico); diferencia suavizada (~50 ms), límite ±12 dB.
- **Reproducción**: WSOLA en directo; cada grano lee el doblaje remuestreado por la razón de afinación (Hermite cúbico), de modo que el tiempo lo fija la posición del grano y la afinación la razón; búsqueda de continuidad sobre una copia mono con interpolación lineal. La ganancia del mapa de nivel se aplica en la salida. Sin cambios: entrada retardada exacta.
