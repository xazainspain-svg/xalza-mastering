# Identidad visual de los plugins (skin kit)

Cada plugin tiene su cara propia: material del panel, color, marcos, mandos, botones, pantalla, trazo, medidor, letra, emblema y distribución.
El dibujo es común; lo que cambia está en `GUI/Identity.h` de cada plugin. El DSP, los parámetros y los presets no dependen de nada de esto.

- `XazaIdentityTypes.h`: vocabulario (23 materiales, 7 cabeceras, 9 marcos, 20 mandos, 6 botones, 6 pantallas, 7 trazos, 7 medidores, 4 distribuciones).
- `XazaSkin.h`: dibujo y `LookAndFeel`. Los colores secundarios y las letras pequeñas se ajustan solos para conservar contraste (4,5:1).
- `XazaUi.cmake`: `xaza_add_identity(<target> TITLE <f> BODY <f> BOLD <f>)` incrusta las tres letras del plugin.
- `fonts/`: letras libres sin modificar; licencias en `fonts/FONT_LICENSES.txt`.

Reglas: ninguna combinación se repite; diseños propios, sin copiar equipos reales; `XAZA_SCREEN;` al principio de un `paint` pasa a los colores de pantalla;
las leyendas nunca nombran un color, lo llevan puesto (`keyText`).

## Visualizador en directo

Cada plugin tiene además su propia escena animada con el audio real, en `GUI/Visualizer.h` (`stage` = lado, tamaño y leyenda; `Scene::draw` = dibujo).

- `XazaVisualTap.h`: anillo sin bloqueos en el procesador. Una línea al principio de `processBlock` (`VisualTap::Block`) copia entrada y salida, y solo mientras hay un editor abierto. No toca el audio.
- `XazaVisual.h`: a 30 Hz calcula una vez espectros, formas de onda, historia, golpes, correlación y niveles (`Frame`) y se los da a la escena, junto con el procesador para leer parámetros y medidores.
- La escena solo lee: nunca escribe parámetros ni bloquea el hilo de audio. La leyenda dice qué se mide; los colores marcados con `*texto*` son los de `Scene::keys()`.
- Plugin nuevo: escribir su `Visualizer.h`; ninguna escena se repite.

## Tres dimensiones

- `Xaza3D.h`: motor propio por software (`World`): perspectiva, orden por profundidad, luz principal, relleno y brillo, sombra suave, suelo con reflejo, transparencias y halos, con bordes suavizados. Sin OpenGL: la ventana no depende del controlador gráfico ni comparte contexto con el DAW.
- El ratón gira la escena (arrastrar), acerca (rueda) y vuelve a la vista inicial (doble clic). Lo resuelve `XazaVisual.h`; la escena no hace nada. Si una escena tarda más de 8 ms por imagen en ese equipo, baja sola de 30 a 20 imágenes por segundo, y a 12 si pasa de 16 ms.
- `XazaSolid.h`: los 20 mandos y 6 botones del vocabulario como sólidos. Cada imagen se calcula una vez por tamaño, posición y estado y se guarda; en reposo no gasta CPU. `XazaSkin.h` lo incluye solo: ningún plugin tiene que pedirlo.
- `XazaSkin.h`: relieve de marcos (`plateShadow`, `plateEdges`), cristal hundido en `screenFill`, canto de la placa y título en relieve.
- El texto de los botones se escribe encima, plano, y se corrige hasta un contraste de 4,5:1.

| N.º | Plugin | Idea | Visualizador |
|---|---|---|---|
| 001 | PRECISION EQ | Instrumento de laboratorio grafito y verde: el original de la casa | OUTPUT SPECTRUM, LAST 2.5 SECONDS |
| 002 | PHASE EQ | Dos ondas en contrafase sobre violeta nocturno | INPUT AGAINST OUTPUT IN FOUR REGIONS: A FLAT RIBBON IS IN PHASE, A SPRING IS TURNED |
| 003 | STEP EQ | Consola esmaltada en menta con mandos a pasos | PEGBOARD: SOLID = OUTPUT, GLASS = TAKEN AWAY, SECOND COLOUR = ADDED |
| 004 | DYNAMIC EQ | Naranja eléctrico que late sobre azul marino | SIX BANDS: SIZE = LEVEL, HEIGHT = GAIN MOVEMENT |
| 005 | PROTOTYPE EQ | Plano técnico: líneas blancas sobre azul cianotipo | TWO CAMS ON ONE SHAFT: UPPER = GAIN, LOWER = OUTPUT; ANGLE = FREQUENCY |
| 006 | TONE EQ | Nogal, latón y crema como un equipo de alta fidelidad | TUNING GLASS: NEEDLES AT THE CENTRE OF THE TONE, BEFORE AND AFTER |
| 007 | PARALLEL EQ | Coral y petróleo partidos en dos con faders en paralelo | FIVE PIPES RUN SIDE BY SIDE AND MEET AT THE OUTPUT |
| 008 | PROGRAM EQ | Burdeos art déco con aluminio torneado | FAN OF THE OUTPUT SPECTRUM, LOW ON THE LEFT, HIGH ON THE RIGHT |
| 009 | AIR EQ | Cielo claro, trazo mínimo y mucho aire | THE HIGHER THE TREBLE, THE MORE SEEDS TAKE OFF |
| 010 | PARALLEL DYN EQ | Negro tejido con magenta y lima en anillos de LED | ELASTIC CLOTH: EVERY BAND PULLS OR PUSHES IT WHERE IT WORKS |
| 011 | TRANSPARENT COMP | Cristal esmerilado casi invisible | GLASS TUBE = INPUT, SOLID CORE = OUTPUT, LAST 8 SECONDS |
| 012 | MULTIMODE COMP | Hexágono de tres caras, una por modo | SIX MEASUREMENTS: THE CRYSTAL AND ITS COLUMNS; THE LIT FACE IS THE MODE |
| 013 | DUAL STAGE COMP | Rojo y negro: dos cuerpos de máquina en serie | TWO PRESSES IN SERIES: STAGE 1, THEN STAGE 2 |
| 014 | TUBE OPTO COMP | Rejilla caliente con válvulas que se encienden al girar | THE HEAT OF THE CELL: BRIGHT = REDUCTION, EMBERS = MEMORY |
| 015 | PRECISION COMP | Acero cepillado de metrología con aguja roja | CALIPER: PEAK-TO-RMS DISTANCE OF THE INPUT AND OF THE OUTPUT |
| 016 | FET COMP | Amarillo de alta tensión: rápido y sin adornos | EVERY FAST REDUCTION JUMPS THE GAP |
| 017 | OPTO COMP | Verde botella martillado, bombilla y aguja crema | THE LAMP DRIVES THE CELL; THE CELL TURNS THE LEVEL DOWN |
| 018 | CHARACTER COMP | Ladrillo y crema con personalidad de pedal clásico | IT SINGS WITH THE OUTPUT AND FROWNS WITH THE REDUCTION |
| 019 | MASTER COMP | Azul medianoche y oro, serifa de sala de mastering | PENDULUM: SWING = PEAKS OVER RMS, BOB LOWERED BY THE REDUCTION |
| 020 | BUS COMP | Plano de metro: varias líneas que llegan a una sola | FIVE LINES, ONE STATION: THE REDUCTION BRINGS THE TRAINS TOGETHER |
| 072 | VOCAL LEVELER | Nivel de burbuja: la voz siempre a nivel | THE BOAT RIDES THE LEVELLED SEA; THE SWELL BEHIND IS THE RAW VOICE |
| 025 | MULTIBAND COMP | Pizarra perforada con arcos por segmentos de cada banda | ONE SPRING PER BAND: THE WEIGHT IS THE LEVEL, THE SHORTENING IS THE REDUCTION |
| 021 | RESONANCE SUPPRESSOR | Sónar bajo el mar que localiza y calma resonancias | SWEEP OVER THE SPECTRUM: TOWERS OF LIGHT ARE RESONANCES BEING CALMED |
| 022 | TONAL BALANCE | Balanza editorial en lavanda y berenjena | SCALES: LOW END ON THE LEFT PAN, TREBLE ON THE RIGHT; THE POINTER IS THE TILT OF THE OUTPUT |
| 023 | TRANSIENT SHAPER | Golpe de cómic: rojo, blanco y tinta negra | EVERY HIT DRAWS ITS OWN BURST: SPIKES = ATTACK, BODY = SUSTAIN |
| 024 | ADAPTIVE TONE | Camaleón: verdes que cambian de un extremo al otro | SKIN OF SCALES: EACH COLUMN IS A BAND, THE COLOUR TURNS WITH THE CORRECTION |
| 026 | DE-ESSER | Oliva sinuoso con una serpiente en S | THE SNAKE HISSES WITH THE SIBILANCE AND LIES STILL WHEN IT IS TAMED |
| 027 | SPECTRAL DUCKER | Amarillo pato sobre azul estanque | DUCKS ON THE POND: THEY DIVE IN THE BANDS WHERE THE GUIDE SIGNAL ENTERS |
| 029 | HARMONIC GENERATOR | Bobina de cobre y plasma violeta | FIVE STRINGS: THE FUNDAMENTAL AND THE HARMONICS IT CREATES |
| 030 | TUBE STAGE MS | Amplificador de tolex tostado con dos válvulas | TWO SPEAKER CONES: THE MID AND THE SIDE PUSH THE AIR |
| 031 | MULTIBAND SATURATOR | Brasa: cada banda se pone al rojo | ONE FIRE PER BAND: THE DRIVE FEEDS THE FLAMES |
| 032 | TWIN DRIVE | Azul de carreras con doble franja blanca | TWO CARS ON THE SAME CIRCUIT: EVEN AGAINST ODD HARMONICS |
| 033 | TAPE STAGE | Magnetófono setentero: beige, marrón y naranja | THE LAST SECONDS, WRITTEN ON THE TAPE BETWEEN THE REELS |
| 034 | IRON STAGE | Hierro fundido martillado y óxido | IRON NEEDLES ALIGN WITH THE FIELD OF THE CORE |
| 035 | CHARACTER DRIVE | Pedal rosa chicle con cuatro personalidades | BUBBLE GUM: SIZE = OUTPUT, WOBBLE = DISTORTION ADDED |
| 036 | MULTITRACK TAPE | Máquina de 24 pistas en azul acero | 24 TRACKS OF TAPE RUNNING UNDER THE HEAD |
| 037 | LOUDNESS CURVE | Globo coral que se infla | THE BALLOON GROWS WITH THE LOUDNESS, THE GLASS ONE IS THE INPUT |
| 038 | BAND ENHANCER | Rótulo de neón en la noche | CITY AT NIGHT: EACH TOWER IS A REGION, NEON = THE FIVE ENHANCED BANDS |
| 039 | PRECISION CLIP | Osciloscopio de fósforo verde | PHOSPHOR: INPUT OVER THE OUTPUT; WHAT IS CUT OFF STANDS OUT |
| 040 | KNEE CLIP | Mostaza y tinta: una línea que dobla la rodilla | THE KNEE BENDS WHEN THE PEAKS PUSH |
| 041 | CURVE CLIP | Plantilla de curvas francesas en papel verde | DRAWN WITH CURVE TEMPLATES: ONE FLOWER EVERY HALF SECOND |
| 042 | MORPH CLIP | Lava líquida que pasa de violeta a naranja | LAVA: DRIVE HEATS IT, MORPH CHANGES ITS SHAPE, LEVEL MAKES IT RISE |
| 043 | MULTIBAND CLIP | Tijera de tres cortes, turquesa y naranja | THREE RIBBONS, THREE CUTS: THE SCRAPS ARE THE CLIPPED PEAKS |
| 044 | ZERO CLIP | Blanco y negro absoluto: cero latencia, cero adornos | ZERO OR ONE: TALL BLOCKS ARE THE WAVE, THE ONES THAT TOUCH THE TOP ARE CLIPPED |
| 045 | TRUE PEAK LIMITER | Cumbre alpina entre azul y nieve | PEAKS AS SUMMITS: THE CEILING IS THE GLASS NO MOUNTAIN CROSSES |
| 046 | MULTIBAND LIMITER | Muro de ladrillo de verdad | THE WALL: EACH COURSE IS A BAND; LOOSE BRICKS ARE REDUCTION |
| 047 | STAGE LIMITER | Telón de teatro y luz dorada en dos etapas | TWO SPOTLIGHTS: STAGE 1 AND STAGE 2 DIM WHAT THEY HOLD BACK |
| 048 | BAND MAXIMIZER | Recreativa de 8 bits: seis columnas al máximo | INVADERS: SIX BANDS COME CLOSER WITH THE REDUCTION, THE CANNON FIRES ON EVERY HIT |
| 049 | TARGET MAXIMIZER | Diana: anillos rojo y azul apuntando al LUFS | THE ARROW LANDS CLOSER THE NEARER THE LOUDNESS IS TO THE TARGET |
| 050 | EASY MAXIMIZER | Sol: un solo gesto, amable y enorme | SUNRISE: THE LOUDER THE MIX, THE HIGHER THE SUN; RAYS = SPECTRUM |
| 051 | FINISH LIMITER | Bandera de meta | THE FLAG WAVES WITH THE OUTPUT, THE LAP TIMES ARE THE LAST PEAKS |
| 052 | MODE LIMITER | Cabina de vuelo verde militar con selector | FLIGHT DECK: PITCH = LOUDNESS, ROLL = STEREO BALANCE, LEFT TUBE = REDUCTION |
| 053 | BASS STEREO | Cono de subgrave moviéndose en la oscuridad | TWO SUBWOOFERS: IF THE CONES MOVE TOGETHER, THE BASS IS MONO |
| 054 | STEREO WIDENER | Atardecer panorámico | SUNSET PANORAMA: THE WIDER THE MIX, THE WIDER THE SKY |
| 055 | MID SIDE | Mitad negro, mitad blanco | MID AND SIDE IN BALANCE: THE LARGER HALF HAS MORE LEVEL |
| 056 | MULTIBAND IMAGER | Prisma que abre la luz en bandas | PRISM: ONE BEAM IN, FOUR BANDS OUT, EACH AS WIDE AS IT SOUNDS |
| 057 | AB COMPARE | A azul contra B naranja | BUTTERFLY: LEFT WING A, RIGHT WING B; EQUAL MIXES MAKE EQUAL WINGS |
| 058 | LOUDNESS ANALYZER | Control de emisión con dígitos ámbar | LOUDNESS RADAR: ONE TURN IS ONE MINUTE, HEIGHT IS LOUDNESS, THE HOOP IS THE TARGET |
| 059 | SPECTRUM ANALYZER | Analizador de banco beige con tubo azul | HEAT RELIEF: LOW NOTES IN FRONT, HIGH NOTES BEHIND, NOW AT THE RIGHT |
| 060 | MONITOR CALIBRATOR | Micrófono de medida sobre papel milimetrado | THE ROOM: WAVES LEAVE THE SPEAKERS AND MEET AT THE CHAIR |
| 061 | PITCH CORRECTOR | Voz pop: magenta y cian que encajan nota a nota | (en la pantalla del propio plugin) |
| 062 | NOTE EDITOR | Partitura en tinta azul | YOUR VOICE WRITTEN ON THE STAVE; THE HARMONY FOLLOWS IN COLOUR |
| 063 | VOCAL ALIGNER | Regla y cinta métrica: todo a la misma línea | ZIP: THE SLIDER CLOSES BOTH TAKES WHERE THE DUB LANDS ON THE GUIDE |
| 064 | VOCAL MATCHER | Dos perfiles que se miran, rosa y melocotón | TWO SINGERS FACE TO FACE: THE CLOSER THE MATCH, THE CLOSER THEY STAND |
| 065 | AUDIO REPAIR | Alfombrilla de corte de taller y llave inglesa | SWEPT AWAY: THE PILE IS WHAT WAS TAKEN OUT OF THE RECORDING |
| 066 | CLASSIC REVERB | Sala de columnas en mármol y oro | HALL: EACH ARCH IS A MOMENT LATER, LIT BY WHAT WAS SAID THEN |
| 067 | DENSE REVERB | Niebla espesa con curvas de nivel | FOG: THE DENSER THE REVERB, THE FEWER HILLS YOU SEE |
| 068 | ECHO DELAY | Sol retro que se repite en el desierto | REPEATED SUNS: ONE FOR EVERY ECHO, AT ITS REAL DISTANCE IN TIME |
| 069 | DETUNE WIDENER | Agua doble: aguamarina y lila | RIPPLES: TWO DETUNED COPIES OF YOUR VOICE CROSS LIKE WAVES |
| 070 | PLATE REVERB | Plancha de acero colgada de sus muelles | SAND ON THE PLATE GATHERS WHERE THE STEEL STANDS STILL |
| 071 | VINTAGE VERB | Digital de los ochenta: rejilla negra y LED rojo | LED WALL: THE TAIL FALLS LINE BY LINE; FEWER BITS, FEWER STEPS |
| 073 | BUCKET DELAY | Cubos de agua pasando de mano en mano | BUCKET BRIGADE: EVERY BUCKET HANDS ITS WATER TO THE NEXT |
| 074 | DESIGN REVERB | Bauhaus: círculo, cuadrado y triángulo | BALL = LOW, CUBE = MID, PYRAMID = HIGH; THEIR COPIES ARE THE TAIL |
| 075 | AIR EXCITER | Destello de champán rosado | CHAMPAGNE: SMALL BUBBLES ARE THE HIGH AIR, LARGE ONES THE MID AIR |
| 076 | MASTER SUITE | Negro y platino: la pieza que reúne a todos | ORBIT: SIX MODULES AROUND THE MASTER, BRIGHTER THE MORE THEY WORK |

## Asistentes: un trabajo útil por plugin
`XazaAssist.h` (sesión, ensayo y barra) + `XazaEar.h` (medidas) + `GUI/Assistant.h` de cada plugin (el trabajo).

1. El botón graba unos segundos de la entrada con `VisualTap::take` (sin reservas ni esperas en el hilo de audio). Empieza cuando llega sonido.
2. En un hilo aparte, `solve (r)` mide la toma, prueba ajustes con una segunda instancia del procesador (`r.set`, `r.render`, `r.search`, `r.choose`, `r.match`) y devuelve la frase.
3. En el hilo de mensajes se aplican solo los mandos que cambian, como gestos automatizables. BEFORE / AFTER va y vuelve.

Reglas: un solo trabajo por plugin y ninguno repetido; la frase dice qué se midió y qué cambió, con números reales; si no hay nada que mejorar o falta material, lo dice y no toca nada; a igual volumen siempre que se pueda. Pruebas en `14_BUILD_SYSTEM/assist_tests`.

| N.º | Botón | Para qué sirve |
|---|---|---|
| 001 | FIND THE PROBLEMS | Encuentra las resonancias que molestan y las corta con la profundidad justa. |
| 002 | CUT THE RUMBLE | Busca la nota más grave y corta por debajo de ella el ruido que solo gasta volumen. |
| 003 | EVEN LEFT AND RIGHT | Mide la diferencia de tono entre izquierda y derecha y las hace coincidir. |
| 004 | TAME THE LOUD NOTES | Localiza las zonas que saltan en las notas fuertes y las sujeta solo en ese momento. |
| 005 | FRAME THE SOUND | Encuentra dónde empieza y acaba el sonido y filtra lo que sobra a ambos lados. |
| 006 | BALANCE THE FOUR ZONES | Acerca graves, medios y agudos al equilibrio de una mezcla terminada. |
| 007 | FILL THE HOLES | Rellena en paralelo las zonas vacías del sonido. |
| 008 | ADD WEIGHT, NOT MUD | Da peso a la nota del bajo sin embarrar los medios graves. |
| 009 | OPEN THE TOP | Abre el aire hasta donde las eses todavía no molestan. |
| 010 | MAKE ROOM FOR THE VOICE | Hace sitio en la música para la voz, solo mientras canta (con sidechain). |
| 011 | LEVEL WITHOUT PUMPING | Iguala el nivel sin que se note el bombeo. |
| 012 | PICK THE MODE | Prueba los tres modos a igual compresión y deja el más natural. |
| 013 | SHARE THE WORK | Reparte el trabajo entre las dos etapas para que ninguna se fuerce. |
| 014 | EVEN BASS NOTES | Iguala las notas del bajo sin perder el ataque. |
| 015 | READ THE SOURCE | Reconoce si suena voz, bajo, batería o mezcla y ajusta el compresor para ello. |
| 016 | KEEP THE SNAP | Aprieta el cuerpo de la batería y deja pasar el primer instante de cada golpe. |
| 017 | HOLD EVERY WORD | Mantiene cada palabra de la voz a la misma distancia. |
| 018 | CRUSH IN PARALLEL | Aplasta una copia y mezcla la cantidad justa para dar cuerpo entre golpes. |
| 019 | MASTER GLUE | Pega el máster con la compresión mínima que ya se nota. |
| 020 | BREATHE IN TIME | Mide el tempo y hace que el compresor respire con él. |
| 021 | FIND THE HARSH ZONE | Encuentra la zona áspera y calma solo lo que silba ahí. |
| 022 | KEEP MY TONE, FIX THE BUMPS | Respeta tu inclinación de tono y corrige solo los bultos. |
| 023 | TIGHTEN THE HITS | Mide la separación entre golpes y los hace más secos y definidos. |
| 024 | FULL AT LOW VOLUME | Compensa graves y aire en las partes suaves para que suenen llenas a bajo volumen. |
| 025 | SET EVERY BAND | Ajusta de una vez los umbrales y ganancias de todas las bandas. |
| 026 | CATCH ONLY THE S | Encuentra la frecuencia de tus eses y baja solo las eses. |
| 027 | FIT THEM TOGETHER | Descubre dónde chocan dos pistas y abre hueco solo ahí (con sidechain). |
| 029 | BASS ON SMALL SPEAKERS | Hace que el bajo se oiga en el móvil creando sus armónicos. |
| 030 | WARM CENTRE, CLEAN SIDES | Calienta el centro (voz, bombo, bajo) y deja limpios los lados. |
| 031 | EVEN HEAT | Calienta cada banda por igual, para que el bajo no se coma la saturación. |
| 032 | EVEN OR ODD? | Escucha si conviene armónico par o impar y pone la cantidad justa. |
| 033 | ROUND THE PEAKS | Redondea los picos con la cinta para ganar margen sin limitador. |
| 034 | THICKEN THE LOWS | Da armónicos propios al grave y elige el núcleo que menos cambia el resto. |
| 035 | DIRT WITHOUT FIZZ | Busca suciedad de verdad y quita el siseo que deja la distorsión. |
| 036 | LINE UP THE MACHINE | Alinea el nivel de grabación como en un estudio. |
| 037 | LOUDER, SAME PEAK | Sube la sonoridad sin subir el pico. |
| 038 | WAKE THE DULL BANDS | Despierta solo las bandas apagadas. |
| 039 | SHAVE THE PEAKS | Recorta tanto pico como se puede antes de que se oiga. |
| 040 | CLIP ONLY THE HITS | Recorta solo las puntas de los golpes. |
| 041 | BEST CURVE FOR THIS | Prueba las cuatro curvas a igual volumen y deja la más limpia. |
| 042 | FIND THE SWEET SPOT | Busca el punto entre suave y duro que da más volumen con la misma limpieza. |
| 043 | LOUD KICK, CLEAN VOICE | Recorta graves y agudos del beat y casi no toca la zona de la voz. |
| 044 | RECORD HOT, NO OVERS | Prepara la grabación para ir alta sin pasarse, con latencia cero. |
| 045 | STREAMING MASTER | Deja el máster a −14 LUFS y −1 dB de pico real para streaming. |
| 046 | STOP THE BASS PUMPING | Sujeta el bajo en su banda para que no hunda toda la mezcla. |
| 047 | SLOW HAND, FAST HAND | Reparte el límite entre la etapa lenta y la rápida para que suene más limpio. |
| 048 | LOUD, NOT DULL | Sube el volumen y busca el ajuste que menos cambia el tono. |
| 049 | HIT THE TARGET | Llega a tu objetivo de LUFS con el estilo que mejor conserva los golpes. |
| 050 | HOW LOUD CAN IT GO? | Encuentra hasta dónde se puede subir antes de estropear el tema. |
| 051 | READY TO DELIVER | Deja el archivo listo para MP3 y streaming: sin picos ocultos y con su dither. |
| 052 | CLUB LOUD | Volumen de club (−8 LUFS) con el modo que más respeta el bombo. |
| 053 | MONO-SAFE BASS | Comprueba qué pierde el bajo en mono y estrecha solo lo necesario. |
| 054 | WIDE, STILL MONO-SAFE | Ensancha hasta un ancho sano sin cambiar la suma en mono. |
| 055 | FIX THE STEREO | Detecta fase invertida y desequilibrio entre canales y lo corrige. |
| 056 | SOLID LOWS, WIDE HIGHS | Graves firmes en el centro y agudos abiertos, banda por banda. |
| 057 | WHAT IS DIFFERENT? | Iguala el volumen de las dos mezclas y dice en qué se diferencian. |
| 058 | WILL IT BE TURNED DOWN? | Dice cuánto bajará cada plataforma tu tema. |
| 059 | NAME WHAT I SEE | Pone nombre y nota a lo que se ve en el espectro. |
| 060 | MEASURE MY ROOM | Mide tu sala con un micrófono y carga la corrección de tus altavoces. |
| 063 | HOW FAR APART ARE THEY? | Mide cuánto se adelanta o retrasa tu toma respecto a la guía y prepara el ajuste. |
| 064 | SET UP THE DOUBLE | Compara tiempo, afinación y nivel del doblaje con la voz principal y decide cuánto copiar. |
| 065 | DIAGNOSE THE RECORDING | Diagnostica la grabación (saturación, clics, zumbido, ruido) y activa solo lo necesario. |
| 066 | ROOM IN TIME | Pone la reverb a tempo: la cola termina justo con el compás. |
| 067 | KEEP THE WORDS CLEAR | Da espacio a la voz sin tapar las sílabas. |
| 068 | LOCK TO THE GROOVE | Encuentra el tempo y coloca los ecos en él. |
| 069 | DOUBLE, MONO-SAFE | Dobla la voz con el retardo que mejor aguanta en mono. |
| 070 | GONE BY THE NEXT HIT | Hace que la cola desaparezca antes del siguiente golpe. |
| 071 | BIG HALL, NO MUD | Mantiene el tamaño de la sala y acorta solo los graves que embarran. |
| 072 | VOICE READY TO MIX | Deja la voz lista para mezclar: puerta, compresión y −18 LUFS. |
| 073 | ECHO IN THE GAPS | Busca el tiempo de eco que cae en los huecos de la voz. |
| 074 | COPY THIS ROOM | Escucha la caída de una sala real y construye la misma reverb. |
| 075 | SHINE, NOT HISS | Da brillo hasta justo antes de que las eses siseen. |
| 076 | MASTER IT | Hace un primer máster completo: tono, pegada, bajo firme y volumen. |
