# ALGORITHM — XAZA Phase EQ

## Bandas
Cada banda se diseña con prototipos analógicos y ajuste de magnitud (Core `MatchedFilter`, sin compresión de frecuencias cerca de Nyquist); si el ajuste no es válido se usa el diseño bilineal. Campana de corte = inversa exacta de la campana de realce (±g se cancelan). Cortes: Butterworth de orden 2/4/6/8 en secciones de 2º orden (12 dB/oct toma la Q del usuario). Notch: bilineal (nulo exacto).

## Mid/Side
Siempre se procesa en M/S: M = (L+R)/2, S = (L−R)/2; L = M+S, R = M−S. Una banda Stereo actúa en M y S (equivale a L/R), Mid solo en M, Side solo en S. Mono: solo la ruta M.

## Modos de fase
- **Minimum**: cascada de biquads en doble precisión (forma directa II traspuesta), latencia 0. Parámetros suavizados (20 ms, frecuencia y Q en escala logarítmica) y rediseño cada 32 muestras.
- **Linear / Mixed**: FIR de N = 8192 tomas a 44,1/48 kHz (16384 a 96 kHz, 32768 a 192 kHz). En los N/2+1 bines: |H| de la curva Minimum y fase φ = Blend · φ_min(desenrollada) − π·k (retardo N/2). IFFT y ventana Tukey en el 1/8 exterior de cada lado. Linear = Blend 0.
- Convolución por particiones uniformes (overlap-save), P = N/32, FFT 2P. Latencia = N/2 + P. Un núcleo nuevo se carga en un segundo juego de espectros y se funde en una partición; mientras los parámetros se mueven se rediseña como mucho cada ~20 ms. Si todas las bandas son Stereo, M y S comparten un solo diseño.
- Cambio de modo: el estado se reinicia y la latencia informada al host cambia (0 ↔ N/2+P).

## Límites conocidos
- La ventana de N muestras limita la fase a baja frecuencia en Mixed (error 0,06–0,12 rad a 50–120 Hz con un corte de 30 Hz 24 dB/oct) y la resolución de magnitud (resolución de bin fs/N = 5,9 Hz a 48 kHz).
- El rediseño del FIR se hace en el hilo de audio (coste medido en TEST_REPORT.md).
