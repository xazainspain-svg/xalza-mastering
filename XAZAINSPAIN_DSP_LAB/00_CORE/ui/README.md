# Identidad visual de los plugins (skin kit)

Cada plugin tiene su cara propia: material del panel, color, marcos, mandos, botones, pantalla, trazo, medidor, letra, emblema y distribución.
El dibujo es común; lo que cambia está en `GUI/Identity.h` de cada plugin. El DSP, los parámetros y los presets no dependen de nada de esto.

- `XazaIdentityTypes.h`: vocabulario (23 materiales, 7 cabeceras, 9 marcos, 20 mandos, 6 botones, 6 pantallas, 7 trazos, 7 medidores, 4 distribuciones).
- `XazaSkin.h`: dibujo y `LookAndFeel`. Los colores secundarios y las letras pequeñas se ajustan solos para conservar contraste (4,5:1).
- `XazaUi.cmake`: `xaza_add_identity(<target> TITLE <f> BODY <f> BOLD <f>)` incrusta las tres letras del plugin.
- `fonts/`: letras libres sin modificar; licencias en `fonts/FONT_LICENSES.txt`.

Reglas: ninguna combinación se repite; diseños propios, sin copiar equipos reales; `XAZA_SCREEN;` al principio de un `paint` pasa a los colores de pantalla;
las leyendas nunca nombran un color, lo llevan puesto (`keyText`).

| N.º | Plugin | Idea |
|---|---|---|
| 001 | PRECISION EQ | Instrumento de laboratorio grafito y verde: el original de la casa |
| 002 | PHASE EQ | Dos ondas en contrafase sobre violeta nocturno |
| 003 | STEP EQ | Consola esmaltada en menta con mandos a pasos |
| 004 | DYNAMIC EQ | Naranja eléctrico que late sobre azul marino |
| 005 | PROTOTYPE EQ | Plano técnico: líneas blancas sobre azul cianotipo |
| 006 | TONE EQ | Nogal, latón y crema como un equipo de alta fidelidad |
| 007 | PARALLEL EQ | Coral y petróleo partidos en dos con faders en paralelo |
| 008 | PROGRAM EQ | Burdeos art déco con aluminio torneado |
| 009 | AIR EQ | Cielo claro, trazo mínimo y mucho aire |
| 010 | PARALLEL DYN EQ | Negro tejido con magenta y lima en anillos de LED |
| 011 | TRANSPARENT COMP | Cristal esmerilado casi invisible |
| 012 | MULTIMODE COMP | Hexágono de tres caras, una por modo |
| 013 | DUAL STAGE COMP | Rojo y negro: dos cuerpos de máquina en serie |
| 014 | TUBE OPTO COMP | Rejilla caliente con válvulas que se encienden al girar |
| 015 | PRECISION COMP | Acero cepillado de metrología con aguja roja |
| 016 | FET COMP | Amarillo de alta tensión: rápido y sin adornos |
| 017 | OPTO COMP | Verde botella martillado, bombilla y aguja crema |
| 018 | CHARACTER COMP | Ladrillo y crema con personalidad de pedal clásico |
| 019 | MASTER COMP | Azul medianoche y oro, serifa de sala de mastering |
| 020 | BUS COMP | Plano de metro: varias líneas que llegan a una sola |
| 072 | VOCAL LEVELER | Nivel de burbuja: la voz siempre a nivel |
| 025 | MULTIBAND COMP | Pizarra perforada con arcos por segmentos de cada banda |
| 021 | RESONANCE SUPPRESSOR | Sónar bajo el mar que localiza y calma resonancias |
| 022 | TONAL BALANCE | Balanza editorial en lavanda y berenjena |
| 023 | TRANSIENT SHAPER | Golpe de cómic: rojo, blanco y tinta negra |
| 024 | ADAPTIVE TONE | Camaleón: verdes que cambian de un extremo al otro |
| 026 | DE-ESSER | Oliva sinuoso con una serpiente en S |
| 027 | SPECTRAL DUCKER | Amarillo pato sobre azul estanque |
| 029 | HARMONIC GENERATOR | Bobina de cobre y plasma violeta |
| 030 | TUBE STAGE MS | Amplificador de tolex tostado con dos válvulas |
| 031 | MULTIBAND SATURATOR | Brasa: cada banda se pone al rojo |
| 032 | TWIN DRIVE | Azul de carreras con doble franja blanca |
| 033 | TAPE STAGE | Magnetófono setentero: beige, marrón y naranja |
| 034 | IRON STAGE | Hierro fundido martillado y óxido |
| 035 | CHARACTER DRIVE | Pedal rosa chicle con cuatro personalidades |
| 036 | MULTITRACK TAPE | Máquina de 24 pistas en azul acero |
| 037 | LOUDNESS CURVE | Globo coral que se infla |
| 038 | BAND ENHANCER | Rótulo de neón en la noche |
| 039 | PRECISION CLIP | Osciloscopio de fósforo verde |
| 040 | KNEE CLIP | Mostaza y tinta: una línea que dobla la rodilla |
| 041 | CURVE CLIP | Plantilla de curvas francesas en papel verde |
| 042 | MORPH CLIP | Lava líquida que pasa de violeta a naranja |
| 043 | MULTIBAND CLIP | Tijera de tres cortes, turquesa y naranja |
| 044 | ZERO CLIP | Blanco y negro absoluto: cero latencia, cero adornos |
| 045 | TRUE PEAK LIMITER | Cumbre alpina entre azul y nieve |
| 046 | MULTIBAND LIMITER | Muro de ladrillo de verdad |
| 047 | STAGE LIMITER | Telón de teatro y luz dorada en dos etapas |
| 048 | BAND MAXIMIZER | Recreativa de 8 bits: seis columnas al máximo |
| 049 | TARGET MAXIMIZER | Diana: anillos rojo y azul apuntando al LUFS |
| 050 | EASY MAXIMIZER | Sol: un solo gesto, amable y enorme |
| 051 | FINISH LIMITER | Bandera de meta |
| 052 | MODE LIMITER | Cabina de vuelo verde militar con selector |
| 053 | BASS STEREO | Cono de subgrave moviéndose en la oscuridad |
| 054 | STEREO WIDENER | Atardecer panorámico |
| 055 | MID SIDE | Mitad negro, mitad blanco |
| 056 | MULTIBAND IMAGER | Prisma que abre la luz en bandas |
| 057 | AB COMPARE | A azul contra B naranja |
| 058 | LOUDNESS ANALYZER | Control de emisión con dígitos ámbar |
| 059 | SPECTRUM ANALYZER | Analizador de banco beige con tubo azul |
| 060 | MONITOR CALIBRATOR | Micrófono de medida sobre papel milimetrado |
| 061 | PITCH CORRECTOR | Voz pop: magenta y cian que encajan nota a nota |
| 062 | NOTE EDITOR | Partitura en tinta azul |
| 063 | VOCAL ALIGNER | Regla y cinta métrica: todo a la misma línea |
| 064 | VOCAL MATCHER | Dos perfiles que se miran, rosa y melocotón |
| 065 | AUDIO REPAIR | Alfombrilla de corte de taller y llave inglesa |
| 066 | CLASSIC REVERB | Sala de columnas en mármol y oro |
| 067 | DENSE REVERB | Niebla espesa con curvas de nivel |
| 068 | ECHO DELAY | Sol retro que se repite en el desierto |
| 069 | DETUNE WIDENER | Agua doble: aguamarina y lila |
| 070 | PLATE REVERB | Plancha de acero colgada de sus muelles |
| 071 | VINTAGE VERB | Digital de los ochenta: rejilla negra y LED rojo |
| 073 | BUCKET DELAY | Cubos de agua pasando de mano en mano |
| 074 | DESIGN REVERB | Bauhaus: círculo, cuadrado y triángulo |
| 075 | AIR EXCITER | Destello de champán rosado |
| 076 | MASTER SUITE | Negro y platino: la pieza que reúne a todos |
