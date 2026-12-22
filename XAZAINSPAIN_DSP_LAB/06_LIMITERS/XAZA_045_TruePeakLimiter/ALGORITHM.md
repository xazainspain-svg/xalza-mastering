# ALGORITHM — XAZA True Peak Limiter 1.0

## Flujo
entrada → Input (rampa 20 ms) → [sobremuestreo F = 1/2/4] → retardo fijo D = 5 ms → ganancia por canal → link → [diezmado] → guarda TP 1 (lookahead 1 ms) → guarda TP 2 (0,5 ms) → Gain Match → salida.

## Etapa principal (DSP/TruePeakLimiterEngine.h, `ProgramGain`)
Por canal, a F·fs, con detector = |x| (2x/4x) o estimación true peak 8x del intervalo (1x, 32 tomas) leído L muestras antes de la salida (L = lookahead):
- gd = min(1, c/|x|), c = techo − 0,20 dB
- gm = mínimo de gd en las últimas L+1 muestras
- gs = media lenta de gm (constante 10 × release, entre 0,1 y 3 s)
- objetivo = 1 + adaptive·(gs − 1)
- gr = min(gm, objetivo + aR·(gr_prev − objetivo))
- g = media de gr en las últimas L muestras (caja)

Cada término promediado es ≤ gd de la muestra que sale, así que la muestra retrasada × g ≤ c (garantía sobre las muestras sobremuestreadas). Con el link, g_c se mueve hacia el mínimo de los dos canales, lo que conserva la garantía de cada canal.

El retardo de señal es fijo (5 ms) y el detector se lee con un retardo de D − L: el lookahead cambia sin cambiar la latencia. Al mover el lookahead se reinicia la ventana (sin asignar memoria) y la caja se rellena con la ganancia actual; durante ese instante la guarda mantiene el techo (prueba "parameter changes").

1x no pasa por filtros: un retardo entero de la misma longitud que el sobremuestreador (127 muestras), así que la salida es idéntica bit a bit a la entrada retrasada si no hay reducción.

## Guarda true peak
Igual que en 039: detector 8x (96 tomas por fase, ambos intervalos alrededor de cada muestra) + LookaheadLimiter del Core, margen 0,18 dB (error máximo de un detector 8x para una sinusoide bajo Nyquist: 1 − cos(π/16) = 0,17 dB), en dos etapas en serie (la segunda elimina el pequeño residuo que crea la modulación de ganancia de la primera). En 1.0 la guarda es por canal con el mismo link que la etapa principal.

## Latencia
127 (filtros de sobremuestreo, igual en 1x) + 5 ms + 16 (detector 1x) + 2 × 48 (detectores de guarda) + 48 + 24 (lookahead de guarda) = 551 muestras a 48 kHz. Constante para todos los parámetros.

## Decisiones
- Detector de la etapa principal = pico de muestra a 2x/4x y true peak 8x a 1x; el residuo y el rizado del diezmado los corrige la guarda.
- El Core no se modifica: `WindowMin` (ventana variable sin asignaciones) y `ProgramGain` son locales del plugin.
