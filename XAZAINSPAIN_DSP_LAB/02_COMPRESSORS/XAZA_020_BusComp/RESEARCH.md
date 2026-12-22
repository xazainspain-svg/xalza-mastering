# RESEARCH — XAZA Bus Comp

- Compresores de bus clásicos (referencia funcional del catálogo 020): controles escalonados, enlace estéreo, release automático. Solo funciones; no se ha modelado ni copiado circuito, aspecto, marca ni presets.
- Topología feedback: con detector en la salida, el ratio efectivo es 2 − 1/R (resultado analítico de L_out = L_in + G(L_out)). **CONFIRMADO** por medida (1,333 / 1,5 / 1,75 / 1,9).
- Release dependiente del programa con dos seguidores: técnica común (Giannoulis, Massberg y Reiss 2012, "Digital Dynamic Range Compressor Design"). Constantes 150 ms / 0,5 s / 1,5 s: elección propia. **HIPÓTESIS** de ajuste, medida con señales sintéticas; falta escucha con material real.
- Rodilla fija de 4 dB: elección propia para un comportamiento de bus suave. **HIPÓTESIS** (no medida con oyentes).
