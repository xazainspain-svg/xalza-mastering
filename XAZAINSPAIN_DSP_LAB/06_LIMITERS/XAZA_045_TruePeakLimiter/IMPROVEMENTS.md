# IMPROVEMENTS — XAZA True Peak Limiter
- I-1: Reducir la latencia (11 ms @48 kHz): filtro de sobremuestreo más corto en 1x o modo de baja latencia.
- I-2: Release adaptativo con efecto medible sobre el bombeo (hoy solo reduce distorsión en graves).
- I-3: Medidor integrado LUFS y LRA con reinicio.
- I-4: Mover WindowMin / ProgramGain / la guarda al Core (hoy duplicada con 039).
- I-5: Dither de salida (TPDF / con forma de ruido) para entregar a 16 bits.
