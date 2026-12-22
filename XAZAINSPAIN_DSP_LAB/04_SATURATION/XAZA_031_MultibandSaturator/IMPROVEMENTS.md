# Mejoras posibles
- CPU: sobremuestreo multietapa con filtros de media banda (hoy un único filtro de 128 tomas por fase; 8x cuesta ~19 % de un núcleo con 3 bandas @48 kHz).
- 2x es económico: con tonos agudos fuertes y drive alto el aliasing sube (−24 dBc a 15 kHz, Hard 18 dB). ADAA de segundo orden ayudaría.
- Cambiar el número de bandas o el carácter de una banda reinicia filtros/estado sin fundido (clic posible); hacer crossfade.
- Auto gain por loudness (K-ponderado) además de la compensación de pequeña señal.
- Prueba en DAW del usuario pendiente.
