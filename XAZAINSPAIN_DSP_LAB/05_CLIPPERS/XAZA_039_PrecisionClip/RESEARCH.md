# RESEARCH — XAZA PRECISION CLIP (catálogo 039)

Referencias funcionales: StandardCLIP (SIR Audio Tools), Acustica Audio ASH, Schwabe Digital Gold Clip, Kazrog KClip 3, Newfangled Audio Saturate.

Etiquetas: **CONFIRMADO** (fuente pública del fabricante o distribuidor citada) · **MEDIDO** (medido en este laboratorio) · **INFERIDO** (deducción técnica razonada) · **HIPÓTESIS** · **NO VERIFICADO**.

> Ninguna de las cinco herramientas comerciales está instalada en este entorno (contenedor Linux sin licencias). **No se ha hecho análisis de caja negra.** Nada de este documento afirma equivalencia sonora con ellas: XAZA Precision Clip es una implementación original basada en matemática pública. La equivalencia **no ha sido validada**.

## 1. Función principal de la categoría
Reducir picos (sobre todo transitorios) por encima de un umbral con una curva estática sin memoria, para bajar el factor de cresta y ganar sonoridad sin el bombeo de un limitador con release. — INFERIDO (definición de la técnica, consistente con las descripciones de todos los fabricantes).

## 2. Características documentadas públicamente
| Producto | Dato | Estado | Fuente |
|---|---|---|---|
| StandardCLIP | Sobremuestreo hasta 256x para reducir aliasing | CONFIRMADO (distribuidor) | yendostarritz.com/audio-plugins/sir-audio-standard-clip |
| StandardCLIP | "Zero latency", recorte "limpio", armónicos | CONFIRMADO (texto comercial; "zero latency" se refiere probablemente al modo sin sobremuestreo — NO VERIFICADO) | gameflip.com (texto del fabricante) |
| KClip 3 | 8 modos de recorte suave (smooth, crisp, tube, tape, germanium, silicon, broken speaker, guitar amp), multibanda + M/S, sobremuestreo hasta 32x con modo online/offline | CONFIRMADO | kazrog.com/products/kclip-3 ; manual KClip 3 v3.6.0 |
| KClip 3 | Multibanda hasta 4 bandas, medición EBU | CONFIRMADO (anuncio) | gearspace.com hilo "Kazrog releases KClip 3" |
| KClip 3 | Varios modos empiezan a colorear muy por debajo del umbral | NO VERIFICADO (opinión de usuarios) | reddit r/AdvancedProduction |
| Gold Clip | Clipper, saturador de sonoridad, contorno de picos de medios/agudos, "true parallel" | CONFIRMADO (descripción del fabricante citada) | gearspace.com hilo "Schwabe Digital Gold Clip"; soundonsound.com |
| ASH | Clipper basado en muestreo de convertidores de hardware (tecnología de Acustica) | CONFIRMADO (reseñas) | youtube "RnG Review ASH Clippers"; "DEEP DIVE: ASH" |
| Saturate | Saturador/clipper con forma de curva editable (spline) | NO VERIFICADO en esta sesión (conocimiento previo, sin fuente abierta consultada) | — |

## 3. Parámetros habituales (INFERIDO del conjunto)
Entrada/drive, umbral o techo, suavidad/rodilla o modo de curva, sobremuestreo, salida, mezcla, monitorización delta, a veces multibanda y M/S, medición de recorte.

## 4. Comportamiento observable
No medido (sin acceso a los plugins). — NO VERIFICADO.

## 5. Fundamentos matemáticos (base de este proyecto)
- Recorte = no linealidad estática y = T·f(x/T), f impar, f'(0)=1, |f| ≤ 1. Las curvas generan armónicos impares; una curva asimétrica añade pares (y CC). — CONFIRMADO (teoría de series de Fourier de funciones impares/pares).
- Una no linealidad amplía el ancho de banda: los armónicos por encima de Nyquist se repliegan (aliasing). Soluciones: sobremuestreo (filtros de interpolación/decimación) y ADAA de primer orden (Parker, Zavalishin, Le Bihan, "Reducing the aliasing of nonlinear waveshaping using continuous-time convolution", DAFx-16). — CONFIRMADO (literatura).
- Tras decimar, la señal recortada limitada en banda presenta picos entre muestras (fenómeno de Gibbs): el techo en muestras no garantiza el techo en true peak (ITU-R BS.1770-4, Anexo 2). — CONFIRMADO + MEDIDO (sin guardián: +3,4 dB sobre el techo con ruido blanco a +18 dB, sección 11 de TEST_REPORT).

## 6. Arquitecturas DSP posibles
1. Curva a tasa base (latencia 0, aliasing fuerte). 2. Sobremuestreo IIR (latencia baja, fase no lineal → los picos cambian de forma y no se alinea bien con la ruta seca). 3. Sobremuestreo FIR de fase lineal (latencia mayor, alineación exacta). 4. ADAA (barato, efectivo a partir de 2x). 5. Muestreo de hardware (enfoque de ASH; requiere el equipo físico). — INFERIDO.
**Elegido:** 3 + 4 + guardián de true peak con lookahead (ver ALGORITHM.md, DECISIONS.md D-004..D-007).

## 7–8. Ventajas y limitaciones
Ventaja: sin memoria → transparente bajo el umbral, sin bombeo. Limitación: distorsión armónica alta en el recorte; aliasing sin sobremuestreo; overshoot entre muestras; latencia del FIR. — INFERIDO, cuantificado en TEST_REPORT.

## 9–10. CPU y latencia
MEDIDO para este proyecto (TEST_REPORT §9, BENCHMARK_RESULTS.csv). Comerciales: NO VERIFICADO.

## 11–15. Artefactos, fase, THD, aliasing, transitorios
MEDIDOS para este proyecto: fase lineal (latencia entera, nulo −76 dB con multitono), THD por curva y drive, IMD SMPTE, aliasing por factor de sobremuestreo y ADAA (TEST_REPORT §§3–6).

## 16. Estéreo
Modo L/R por canal (el guardián enlaza los canales) y modo M/S (el recorte actúa en M y S; el guardián actúa después en L/R). — Diseño propio.

## 17. Alternativas algorítmicas
ADAA de segundo orden; spline editable por el usuario (tipo Saturate); recorte multibanda con cruces LR4 (XazaDSP Core ya incluye `MultibandSplitter`); recorte dependiente de la frecuencia; muestreo de convertidores (no aplicable sin hardware). — HIPÓTESIS/futuro, ver IMPROVEMENTS.md.

## 18. Posibles mejoras
Ver IMPROVEMENTS.md (cada una con evidencia y estado).

## 19. Fuentes técnicas
- ITU-R BS.1770-4 (2015), Anexos 1–2: medición de sonoridad y true peak.
- EBU Tech 3341 / 3342: casos de prueba de sonoridad y LRA.
- J. Parker, V. Zavalishin, E. Le Bihan, DAFx-16: ADAA.
- J. F. Kaiser (1974): ventana de Kaiser y fórmula de beta.
- R. Bristow-Johnson, "Audio EQ Cookbook" (biquads del Core).
- Páginas de producto citadas en la sección 2.

## 20. Nivel de certeza
Las conclusiones de diseño se apoyan en datos MEDIDOS en este laboratorio. Las comparaciones con productos comerciales quedan **NO VERIFICADAS** hasta disponer de licencias legales para pruebas de caja negra (procedimiento: 11_TEST_SIGNALS + Benchmarks/measure.py sustituyendo el renderizador por el host del plugin comercial).
