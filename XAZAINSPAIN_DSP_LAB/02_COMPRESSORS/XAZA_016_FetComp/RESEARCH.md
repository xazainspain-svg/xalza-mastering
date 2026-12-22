# RESEARCH — XAZA FET Comp

- Referencia funcional (catálogo 016): compresores FET de estudio: umbral fijo que se alcanza con la ganancia de entrada, ataque en microsegundos, ratios altos y el modo de "todos los ratios" conocido por su sobrecompresión. Solo funciones; no se ha modelado ni copiado circuito, aspecto, marca ni presets.
- Modo All: la curva (rodilla 12 dB y término −0,2·softRelu) es **diseño propio**; reproduce de forma medible la idea de que los picos muy fuertes salgan más bajos. No pretende igualar la medida de ningún equipo (**NO VERIFICADO** frente a hardware).
- Saturación tanh con ADAA de 1.er orden (Parker, Zavalishin, Le Bihan, DAFx-16) y sobremuestreo 4x: alias medido −147 dBc con 15 kHz a −24 dBFS y Color 100 % (**MEDIDO**).
- Constantes (umbral −20 dBFS, rodillas 6 / 12 dB, rango de Color ±12 dB): elección propia. **HIPÓTESIS** de ajuste; falta escucha con material real.
