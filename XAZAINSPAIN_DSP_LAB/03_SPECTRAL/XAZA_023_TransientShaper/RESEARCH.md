# Investigación
- Diseño de transitorios por diferencia de envolventes (rápida/lenta) independiente del nivel: técnica pública de procesado de dinámica (INFERIDO de la literatura general de seguidores de envolvente; la implementación concreta es propia).
- Problema medido durante el desarrollo: con envolventes de pico directas sobre |x|, un tono estable de 1 kHz recibía +2,76 dB (rizado de la onda rectificada); se resolvió con el máximo deslizante de 15 ms (+0,000 dB).
- Problema medido: con subida suavizada, un Sustain realzado subía +11 dB los primeros 0,4 ms del golpe siguiente (pico de salida > entrada); se resolvió con subidas instantáneas de E_fast/E_long y bajadas inmediatas de la ganancia.
- Modeladores de transitorios del mercado: referencia funcional (Attack/Sustain sin umbral). Sin código, aspecto ni presets de terceros.
