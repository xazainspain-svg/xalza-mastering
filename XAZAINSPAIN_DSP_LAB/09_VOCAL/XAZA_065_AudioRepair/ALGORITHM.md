# Algoritmo — XAZA Audio Repair

Orden: etapa temporal por bloques (de-clip → de-click) → notches de zumbido → STFT (de-noise). Latencia = K + LA + N (512 + 128 + 2048 @48 kHz).

- **Etapa temporal**: anillo por canal; cada K = 512 muestras se procesa un bloque con 128 de anticipación y 256 de contexto.
- **De-clip**: tramos de ≥ 2 muestras con |x| ≥ nivel de recorte; se redibujan con un Hermite cúbico entre las pendientes de fuera del tramo, conservando max(|interpolado|, |original|).
- **De-click**: LPC orden 16 (autocorrelación + Levinson, ventana Hann) sobre el bloque con contexto; residuo hacia delante y hacia atrás; umbral = T·σ (σ robusta por MAD, T = 12 − 0,08·Sensitivity, mínimo 2e-3·RMS). Un clic empieza donde salta el residuo hacia delante y acaba donde cae el residuo hacia atrás; margen −3/+2 muestras. Se reestima el predictor sin las muestras marcadas y se rellenan por interpolación AR de mínimos cuadrados (minimiza la energía del error de predicción; sistema Toeplitz resuelto por Cholesky).
- **De-hum**: notches RBJ de 2 Hz de ancho en k·f (k ≤ armónicos, < 0,45·fs), fundido de 20 ms al activar/cambiar.
- **De-noise**: STFT N = 2048 @48 kHz, salto N/4, ventana √Hann. Ganancia Wiener con SNR a priori decision-directed (0,96), suelo = −Reduction, suavizado de 3 bins. Ruido: perfil aprendido (media de potencia mientras LEARN) o estimación adaptativa: mínimo de la potencia suavizada 50 ms, que solo sube (3 dB/s) en bins cuya potencia fluctúa como ruido (cambio entre marcos suavizado 200 ms > 0,4·media²); los bins tonales toman la estimación del bin ruidoso más cercano; factor 1,5.
- Con todos los módulos apagados la STFT sigue corriendo pero la salida se toma del camino retardado (fundido de 20 ms): copia exacta.
