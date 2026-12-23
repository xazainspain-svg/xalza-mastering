# CHANGELOG — XAZA PRECISION EQ

## 1.10.0 — 2026-12-23
- Visualizador en 3D: «OUTPUT SPECTRUM, LAST 2.5 SECONDS». Se gira arrastrando, la rueda acerca y el doble clic vuelve a la vista inicial.
- Mandos, botones, marcos y pantallas con volumen. Sonido, parámetros y presets sin cambios.

## 1.9.0 — 2026-12-22
- Botón nuevo **FIND THE PROBLEMS**: encuentra las resonancias que molestan y las corta con la profundidad justa. Escucha 8 s, ensaya con el propio motor, ajusta los mandos y explica el resultado; BEFORE / AFTER para comparar.
- Sonido, parámetros y presets sin cambios.

## 1.8.0 — 2026-12-22
- Visualizador propio con el audio en directo (`GUI/Visualizer.h`): «OUTPUT SPECTRUM, LAST 2.5 SECONDS».
- Ventana algo mayor para hacerle sitio. Sonido, parámetros y presets sin cambios.

## 1.7.0 — 2026-12-22
- Identidad visual propia: instrumento de laboratorio grafito y verde: el original de la casa. Panel, mandos, medidor, letra, emblema y distribución definidos en `GUI/Identity.h`.
- Las leyendas de las gráficas llevan el color de su curva en vez de nombrarlo. Repintado parcial correcto con la ventana reescalada.
- Sonido, parámetros y presets sin cambios.

## 1.6.0 — 2026-12-22
- Petición del usuario: rango del EQ hasta **40 kHz** (antes 30 kHz). Parámetro Frequency 10 Hz … 40 kHz y gráfico 20 Hz … 40 kHz (marca 30k).
  Por encima de 0,49·fs la frecuencia se limita como antes: a 44,1/48 kHz una banda no pasa de ~21,6/23,5 kHz; los 40 kHz solo son reales a 88,2 kHz o más. La zona por encima de Nyquist sigue sombreada.
- Petición del usuario: el recuadro de la banda (frecuencia y parámetros) queda **fijo arriba a la izquierda** del gráfico; ya no se mueve con el nodo ni se arrastra. La burbuja de información del nodo también es fija, debajo del panel. La leyenda de atajos pasa abajo a la derecha.
- Compatibilidad: el estado guardado guarda Hz reales y se restaura igual; la automatización de Frequency ya grabada en el host (valor normalizado) apuntará a otra frecuencia porque el rango cambió.
- Tests 20/20 (32.589 aserciones), pluginval nivel 10 (Linux, con interfaz) OK.

## 1.5.1 — 2026-12-21
- Corrección (informada por el usuario en su DAW): el panel flotante de banda se movía con el nodo mientras se giraban sus propios mandos, lo que hacía casi imposible usarlo. Ahora el panel solo sigue al nodo cuando se arrastra el nodo en el gráfico (o en bandas con seguimiento de tono si no se está usando el panel); al editar desde el panel se queda quieto.
- El panel se puede mover arrastrando su fondo y se queda donde se deja.
- pluginval nivel 10 (Linux, con interfaz) OK; prueba manual bajo Xvfb: girar FREQ de 95 Hz a 30 kHz y GAIN no mueve el panel.

## 1.5.0 — 2026-12-21
- Flujo híbrido (petición del usuario: "estilo Pro-Q y Soothe"; diseño propio, sin copiar aspecto):
  - **Edición sobre el gráfico:** al seleccionar un nodo aparece un panel flotante junto a él (ON, tipo, pendiente si es
    corte, ruta, modo STATIC/DYNAMIC/RESONANCE, TRACK PITCH y solo los mandos que ese modo usa). Clic en vacío o Esc lo
    cierra; Supr/Retroceso borra la banda. Desaparece la fila de 24 pestañas.
  - **Capa de resonancias:** barra global DEPTH (0–200 %), SHARPNESS (±12 dB sobre la sensibilidad), SELECTIVITY
    (0,5–2× el ancho), SPEED (0,25–4× ataque/release) para todas las bandas Resonance; botón **+ SMOOTH** que crea una
    banda Resonance de espectro completo; en bandas Resonance el nodo marca la profundidad y arrastrarlo hacia abajo la aumenta.
  - **MIX** (seco alineado por latencia) y **DELTA** (escuchar solo lo que cambia el EQ).
- Parámetros nuevos: r_depth, r_sharp, r_select, r_speed, mix, delta. Pruebas: 20 grupos (mix/delta exactos; profundidad
  global 50 % → −6,00 dB y 100 % → −11,97 dB sobre banda de 12 dB).

## 1.4.0 — 2026-12-21
- Usabilidad (petición del usuario tras probarlo en FL Studio; sin quitar funciones, audio sin cambios):
  selector de modo por banda STATIC / DYNAMIC / RESONANCE en lugar de dos interruptores; los controles avanzados
  solo aparecen en el modo que los usa (en STATIC el panel se pliega con una indicación); burbuja con los datos de la
  banda al pasar el ratón o arrastrar; arrastre relativo con Shift = ajuste fino; cursor de mano sobre los nodos;
  mensaje de inicio cuando no hay bandas; pestañas de bandas sin usar atenuadas; ayudas emergentes (tooltips).

## 1.3.0 — 2026-12-21
- **Seguimiento de armónicos** por banda (diseño propio; inspiración solo funcional): detector de tono YIN causal
  sobre la suma mono de la entrada (40–1500 Hz, `DSP/PitchTracker.h`). Con **Track Pitch** activo, la frecuencia de la
  banda = tono detectado × **Harmonic** (1–16), con deslizamiento de 20 ms; en silencio o sin tono se mantiene la última.
  Funciona con todos los tipos y con los modos dinámico y Resonance. Sin latencia añadida.
- Interfaz: botón TRACK PITCH, mando HARMONIC (ocupa el lugar de FREQUENCY), lectura del tono (Hz, nota, cents).
  Presets: Harmonic Tracker (Vocal), Bass Fundamental Lock. 18 grupos de prueba.

## 1.2.0 — 2026-12-21
- Modo **Resonance** por banda (supresión espectral de resonancias, diseño propio): la banda deja de filtrar y define
  una región (tipo/frecuencia/Q) donde los picos estables que sobresalen de la envolvente espectral local se reducen.
  Parámetros nuevos: Resonance, Sensitivity (0–24 dB), Envelope Width (0,25–4 oct); usa Ratio, Attack, Release y
  |Range| como profundidad. Rutas Stereo (enlazado) / Mid / Side / Left / Right.
- STFT sqrt-Hann, salto N/4, N = 1024/2048/4096 según fs (~21–23 ms). Latencia notificada al host **solo** mientras
  alguna banda está en modo Resonance; sin bandas Resonance la salida sigue siendo bit a bit la de 1.1 (latencia 0).
- Bypass con la señal seca retrasada la misma latencia. Curva roja de reducción en vivo. Presets: Resonance Tamer
  (Vocal), Harshness Smoother (Master). 16 grupos de prueba.

## 1.1.0 — 2026-12-21
- Hasta 24 bandas, creadas con doble clic y borradas con doble clic o desde el menú de banda (clic derecho).
- Modo dinámico por banda (Bell, shelves, Tilt): umbral, ratio, ataque, release y rango (corte o realce), detector
  limitado a la banda, rodilla suave; curva dinámica en vivo en la interfaz.
- Bandas 1–8 conservan IDs y valores por defecto: las sesiones de 1.0.0 se abren igual.
- Presets nuevos: Dynamic Harshness Control, Dynamic Bass Control. 12 grupos de prueba.

## 1.0.0 — 2026-12-21
- Primera versión: motor `xaza::eq::Engine` sobre XazaDSP Core 1.1.0 (nuevo `MatchedFilter.h`).
- 8 bandas: Bell, Low/High Shelf, Low/High Cut 6–96 dB/oct, Notch, Tilt; ruta Stereo/Mid/Side/Left/Right.
- Diseños "matched" al prototipo analógico, fase mínima, latencia cero.
- Automatización con interpolación de coeficientes por muestra; cambios discretos con fundido; independiente del bloque.
- Auto gain estático K-ponderado; bypass con fundido de 20 ms.
- Plugin JUCE (VST3 + Standalone; AU en macOS): nodos arrastrables, analizador FFT, interfaz escalable, 8 presets.
- Pruebas: 9 grupos Catch2, pluginval nivel 10, mediciones reproducibles.
