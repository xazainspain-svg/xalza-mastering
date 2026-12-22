# RESEARCH — XAZA Master Comp

- Referencia funcional (catálogo 019): compresores de mastering transparentes con detección de pico y RMS separadas, cada una con su propio release, un control de cuánto pesan los picos y sensibilidad estéreo ajustable. Solo funciones; no se ha copiado código, aspecto, marca, nombres de controles propios ni presets.
- Combinación L = max(L_rms, L_pk − Crest): elección propia (**HIPÓTESIS** de diseño; efecto **MEDIDO** en TEST_REPORT.md).
- Curva y rodilla: Core `compressorGainDb` (**MEDIDO**: 0,0000 dB frente a la fórmula).
- Valores por defecto (umbral −18, ratio 2, rodilla 6, crest 12, releases 80 / 400 ms): **HIPÓTESIS** de ajuste, sin validar con material real.
