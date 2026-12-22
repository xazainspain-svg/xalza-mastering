# Algoritmo — XAZA Vintage Verb

- Entrada mono (L+R)/2 → límite de banda (Butterworth 4.º orden = biquads Q 0,541 y 1,307) → predelay → 4 pasa-todo de difusión (1,43/2,17/3,53/5,71 ms × tamaño del programa, g 0,7·Diffusion).
- Anillo de 4 etapas: la salida de la última vuelve a la primera; la entrada entra en la etapa 1 (+) y en la 3 (−). Cada etapa: pasa-todo (g según programa × Diffusion) → retardo leído con interpolador pasa-todo y modulación aleatoria suavizada (hasta 1,2 ms × Depth) → decaimiento gM·y + (gB − gM)·LP_crossover(y) → paso bajo Treble Cut.
- g = 10^(−3·L/(fs·RT)) con L = longitud de la etapa (pasa-todo + retardo) y RT = Mid Decay o Bass Decay.
- Salidas: 9 tomas por lado con signos alternos, límite de banda de salida, cuantificación opcional (redondeo a 2^−15 o 2^−11), Width por M/S, Mix lineal.
