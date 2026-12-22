# Investigación
- Excitadores de altas frecuencias del mercado: referencia funcional (realce de aire que no endurece los pasajes brillantes, opción de armónicos). Sin código, aspecto, nombres de modos ni presets de terceros; su implementación interna no está publicada (NO VERIFICADO).
- Realce en paralelo con filtros reales positivos: |1 + a·H| ≥ 1 cuando Re H ≥ 0 (CONFIRMADO, propiedad matemática; MEDIDO mínimo +0,000000 dB). Un pasa-altos de 2.º orden con Q 0,707 no la cumple (fase > 90°): la primera versión daba −2,03 dB a 5 kHz con High Air +8 @10 kHz (MEDIDO) y se cambió a 1.er orden.
- Rango de retirada de 12 dB, detector de 3 ms y tiempos 1/60 ms: elecciones de diseño (HIPÓTESIS sobre lo que suena natural), pendiente de escucha.
- ADAA de 1.er orden con la antiderivada log cosh: técnica publicada (Parker et al., DAFx 2016, CONFIRMADO como técnica).
