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
