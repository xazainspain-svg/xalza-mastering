# DECISIONS — XAZAINSPAIN DSP LAB

| ID | Fecha | Decisión | Motivo / evidencia |
|---|---|---|---|
| D-001 | 2026-12-20 | El laboratorio vive en `XAZAINSPAIN_DSP_LAB/` dentro del repo `xalza-mastering`, sin tocar la colección existente | Reutilizar historial, CI y algoritmos auditados; independencia por proyecto |
| D-002 | 2026-12-20 | XazaDSP Core es C++20 solo cabeceras **sin JUCE** | Pruebas y mediciones sin framework; cada plugin funciona aislado; portable a CLAP/AU |
| D-003 | 2026-12-20 | Catch2 3.7.1 (BSL-1.0) para pruebas, FetchContent | Licencia permisiva, no se distribuye |
| D-004 | 2026-12-20 | Precision Clip: sobremuestreo FIR de fase lineal con latencia constante para todos los factores | Ruta seca alineada exactamente (mix/delta), el host no recibe cambios de latencia |
| D-005 | 2026-12-20 | ADAA solo desde 2x; ecualizador de caída de 7 taps a 2x y 3 taps a ≥4x | A 1x la caída de agudos no se corrige con un filtro corto (medido −0,36 dB a 18 kHz a 2x con el corrector antiguo) |
| D-006 | 2026-12-20 | Ruta húmeda limitada a 0,95·Nyquist (≤ 48 kHz) o a 24 kHz (tasas altas) | Energía de recorte cerca de Nyquist producía +0,25..+0,45 dB de true peak no detectable; ahora ≤ +0,06 dB antes del margen |
| D-007 | 2026-12-20 | Guardián TP de 2 etapas con margen 0,10 dB | Garantiza ≤ techo frente a reconstrucción de referencia (peor caso medido −1,002 dBTP) |
| D-008 | 2026-12-20 | Presets de fábrica en la interfaz, no como programas del host | Lección de la colección: con varios programas pluginval falla la restauración de estado |
| D-009 | 2026-12-20 | `build.yml` ignora `XAZAINSPAIN_DSP_LAB/**`; el laboratorio tiene su propio workflow | Evitar 1,5 h de CI de la colección por cambios del laboratorio |
| D-010 | 2026-12-20 | Los ZIP de 15_RELEASES no se versionan; se publican en la carpeta del proyecto | Evitar binarios en el historial de git |
| D-011 | 2026-12-21 | Precision EQ 1.0: fase mínima, latencia cero, diseños "matched" (Vicanek generalizado) en vez de sobremuestreo | Error frente al analógico ≤ 1,3 dB en el peor caso medido (bilineal 7,9 dB) sin latencia; modo lineal aplazado a 1.1 |
| D-012 | 2026-12-21 | Interpolación de coeficientes muestra a muestra sobre rejilla fija de 16 | Salto de ganancia −74 dB → −115 dB; salida independiente del bloque |
| D-013 | 2026-12-21 | `MatchedFilter.h` va al Core (1.1.0) | Lo reutilizarán limitador, compresores (filtros de sidechain) y la suite |
| D-014 | 2026-12-21 | Precision EQ 1.1: 24 bandas fijas creadas a demanda (no ilimitadas) | Los hosts necesitan un número fijo de parámetros automatizables |
| D-015 | 2026-12-21 | Modo dinámico feed-forward con detector limitado a la banda y Δ en la rejilla de 16 | Latencia 0, bit a bit igual a la banda estática bajo el umbral |
| D-016 | 2026-12-21 | Supresión de resonancias dentro de Precision EQ como modo por banda (decisión del usuario); STFT única por canal tras los IIR, latencia solo si está activo | Una sola herramienta; sin coste ni latencia para quien no lo usa |
| D-017 | 2026-12-21 | Seguimiento de armónicos con YIN causal (método publicado) sobre la entrada diezmada a ~12 kHz; la banda sigue f0 × armónico con su suavizado de 20 ms | Latencia 0, CPU baja (1,43 % con 4 bandas a 48 kHz), sin clics por la interpolación existente |
| D-018 | 2026-12-21 | Interfaz 1.5: edición en panel flotante junto al nodo + capa global de resonancias (macros DEPTH/SHARPNESS/SELECTIVITY/SPEED, MIX, DELTA) | El usuario pidió un flujo híbrido tipo Pro-Q + Soothe; diseño propio |
| D-019 | 2026-12-21 | True Peak Limiter: etapa principal de pico de muestra a 1x/2x/4x con retardo fijo de 5 ms (lookahead variable sin cambiar latencia) + guarda TP de 039 por canal con link | Latencia constante; techo demostrable; 4x deja casi sin trabajo a la guarda |
| D-020 | 2026-12-21 | Release adaptativo = release rápida hacia una media lenta de la reducción; se documenta su efecto medido (menos distorsión en graves) y no se afirma anti-bombeo | La métrica de bombeo no mejoró (TEST_REPORT) |
| D-021 | 2026-12-21 | Transparent Comp: feed-forward de latencia cero, suavizado en dB con branching (Giannoulis 2012), detector pico↔RMS continuo, mix con seco sin retardo | Latencia 0 y curva exacta; bit a bit transparente bajo umbral |
| D-022 | 2026-12-21 | Auto Release = segundo suavizador lento (5× release) combinado con min() | Medido: tras 2 s de reducción recupera en 1153 ms y tras 20 ms en 231 ms (igual que sin él) |
| D-023 | 2026-12-21 | Multiband Saturator: árbol LR4 con allpass (suma plana) + ADAA1 sobremuestreado 2x/4x/8x con la misma latencia en los tres; Level Comp = 1/(drive·pendiente en el punto de trabajo) | Suma medida plana ±0,0000 dB; el drive cambia el carácter sin subir las partes suaves; cambiar el factor no mueve la línea de tiempo |
| D-024 | 2026-12-21 | Por petición del usuario ("haz los otros plugins todos de una vez") los plugins se encadenan en el orden de MASTER_PLAN sin esperar aprobación entre ellos; entregas por tandas con instalador | Instrucción del usuario |
| D-025 | 2026-12-22 | Loudness Analyzer: paso de señal intacto (latencia 0) con LoudnessMeter/TruePeakDetector del Core; objetivos de streaming marcados como INFERIDO y objetivo Custom | Los valores de plataformas no son normas y cambian |
| D-026 | 2026-12-22 | Mid Side: Mono Bass con LR4 en S y el pasa-todo equivalente en M (fase M/S conservada sobre el corte); neutro = paso bit a bit; todos los conmutadores como matrices con rampa de 20 ms | Imagen intacta sobre el corte y sin clics al automatizar |
| D-027 | 2026-12-22 | Multiband Comp: latencia 0 con LR4 + compensación pasa-todo; mix/delta contra la suma seca de bandas (misma fase); banda Off = sin compresión pero sigue en el divisor | Suma plana medida 0,0000 dB y mezcla paralela sin filtrado en peine |
| D-028 | 2026-12-22 | Orden: 023 transitorios antes que 021/022 (investigación) | Entregar antes lo que no depende de investigación abierta |
| D-029 | 2026-12-22 | Transient Shaper: detector con máximo deslizante de 15 ms y envolventes de subida instantánea; ganancia con bajadas inmediatas | Medido: sin ello, tono estable +2,76 dB y realce de sustain +11 dB sobre el inicio siguiente |
| D-030 | 2026-12-22 | Resonance Suppressor: STFT raíz-Hann con salto N/4 y N según la frecuencia (resolución ~47 Hz constante, latencia N); exceso sobre la media en dB del entorno de Width octavas; seco = entrada retrasada del mismo anillo | Latencia constante y exacta; paso intacto cuando nada sobresale; mix sin filtrado en peine |
| D-031 | 2026-12-22 | Tonal Balance: análisis por tercios de octava con solapamiento fraccional de bins, corrección solo de forma (media de región restada), límites y Gate por nivel de región; aplicación STFT de fase cero con N 2048@48k | Pendiente exacta medible (+3,01 dB/oct en ruido blanco); sin cambio de nivel global por diseño; resolución en graves de ~23 Hz |
