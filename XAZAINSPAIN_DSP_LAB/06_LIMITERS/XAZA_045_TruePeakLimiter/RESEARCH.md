# RESEARCH — XAZA True Peak Limiter (catálogo 045)

Etiquetas: CONFIRMADO · MEDIDO · INFERIDO · HIPÓTESIS · NO VERIFICADO.

> No hay limitadores comerciales instalados en este entorno: **no se ha hecho análisis de caja negra** ni se afirma equivalencia sonora con ningún producto. Implementación original sobre métodos publicados.

## 1. Función
Impedir que la señal supere un techo, incluidos los picos reconstruidos entre muestras, con la menor distorsión y bombeo posibles. — INFERIDO (definición de la categoría).

## 2. Base normativa
| Dato | Estado | Fuente |
|---|---|---|
| True peak se mide sobremuestreando (≥4x a 48 kHz) y tomando el máximo absoluto | CONFIRMADO | ITU-R BS.1770-4, Anexo 2 |
| Nivel máximo de true peak recomendado −1 dBTP en producción | CONFIRMADO | EBU R 128 |
| Las plataformas de streaming recomiendan ≈ −1 dBTP | NO VERIFICADO en esta sesión (sin fuente consultada) | — |

## 3. Parámetros habituales (INFERIDO)
Ganancia de entrada, techo, release (a veces automático), lookahead, link estéreo, sobremuestreo, monitorización delta, medición de reducción y sonoridad.

## 4. Fundamentos usados
- Limitador con lookahead, mínimo deslizante y suavizado en caja (garantía sin sobrepasos): diseño del Core (Dynamics.h), MEDIDO en 039.
- Release de dos constantes (rápida hacia una media lenta): técnica clásica de control automático de ganancia — INFERIDO; parámetros propios, MEDIDOS en TEST_REPORT.md.
- Sobremuestreo polifásico Kaiser-sinc del Core.
