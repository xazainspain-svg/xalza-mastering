# RESEARCH — XAZA PRECISION EQ (catálogo 001)

Etiquetas: **CONFIRMADO** (fuente pública citada) · **MEDIDO** (medido en este laboratorio) · **INFERIDO** · **HIPÓTESIS** · **NO VERIFICADO**.

> No hay EQ comerciales instalados en este entorno: **no se ha hecho análisis de caja negra** ni se afirma equivalencia
> sonora con ningún producto. XAZA Precision EQ es una implementación original basada en literatura pública.

## 1. Referencias funcionales
| Producto / fuente | Dato | Estado | Fuente |
|---|---|---|---|
| FabFilter Pro-Q 4 | Hasta 24 bandas; pendientes 6–96 dB/oct; modos Zero Latency, Natural y Linear Phase | CONFIRMADO (texto del fabricante citado en prensa y tiendas) | mixing.co.kr/en/29887 ; gearspace.com hilo "FabFilter releases Pro-Q 4" |
| FabFilter Pro-Q 4 | "Improved analog matching in zero latency and natural phase mode" | CONFIRMADO (texto comercial) | frontendaudio.com (ficha Pro-Q 4) |
| M. Vicanek, *Matched Second Order Digital Filters* (2016) | Polos por invarianza al impulso + ceros ajustados en magnitud a DC, Nyquist y frecuencia central | CONFIRMADO (artículo público) | vicanek.de |
| R. Bristow-Johnson, *Audio EQ Cookbook* | Diseños bilineales de bell/shelf/pasos (referencia de comparación) | CONFIRMADO | w3.org/TR/audio-eq-cookbook |

## 2. Problema técnico objetivo
Los diseños bilineales comprimen el eje de frecuencias cerca de Nyquist: una campana de +12 dB, Q 1 a 16 kHz a 48 kHz
se estrecha y pierde ~6 dB respecto al prototipo analógico (MEDIDO: `Benchmarks/results/response_error.csv`).
Alternativas: sobremuestreo (latencia + filtros), fase lineal (latencia y pre-eco) o diseño "matched" a latencia cero.
v1.0 usa la tercera; la fase lineal queda como mejora (IMPROVEMENTS.md I-3).

## 3. Lo que NO se ha verificado
- Cómo implementa cada EQ comercial su "analog matching" (NO VERIFICADO; no publicado).
- Ninguna comparación auditiva o medida contra productos comerciales.
