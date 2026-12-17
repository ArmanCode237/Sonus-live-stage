# CHANGELOG UI

## v59 — DX7 y D-50: notas colgadas o mudas; editores con recuadros grises

- **D-50 · notas mudas:** cuando se acababan las voces de la capa (por ejemplo, con el pedal pisado: todas las teclas seguían ocupando su voz), el motor descartaba la nota nueva, como el D-50 original. Ahora la nota nueva toma la voz de la nota más antigua (primero una cuya tecla sigue abajo pero ya no suena). Cambio local en `third_party/picofaced5/include/d5_engine/d5_patch.h` (`Tone::note_on`, `steal_slot`).
- **D-50 · notas colgadas:**
  - en DUAL / SPLIT, la parte Lower se retrasa 4 ms con una cola de 32 eventos. Un acorde rápido (pulsado y soltado dentro del mismo bloque) o soltar el pedal con muchas notas la desbordaba, y un note-off podía ejecutarse antes que su note-on (nota Lower colgada). La cola ahora tiene 512 eventos;
  - con el modo de voz **MONO / LEGATO** del synth, la pila de notas MONO y la lista de teclas del D-50 eran la misma, y el note-off no llegaba al motor. El D-50 (y el MT-32) usan ahora su propia lista y tocan con sus propios key modes;
  - el note-off se manda con la misma nota que recibió el note-on, aunque OCTAVE / SEMI / transposición hayan cambiado mientras la tecla estaba abajo.
- **DX7:**
  - en **MONO / LEGATO**, msfa seguía tocando la primera tecla (la voz se reutilizaba sin avisar al motor). Ahora MONO reinicia la nota con la tecla nueva y LEGATO la mueve sin reiniciar sus envolventes (`Dx7LayerEngine::legato`; msfa no se modificó);
  - una capa que se apaga, el synth que se apaga o un cambio de motor (DX7 → otro → DX7) ya no dejan teclas abajo dentro de msfa (podían volver a sonar sin nada que las soltara).
- **Prueba nueva** `tests/v59_engine_notes.cpp` (`LiveStageEngineNotesCheck`): capa apagada con teclas abajo, cambio de motor, MONO / LEGATO, pedal con más notas que la polifonía, acordes DUAL rápidos y octava cambiada con una tecla abajo. Con una carpeta como argumento recorre todos los cartuchos DX7: las 1120 voces de fábrica suenan y se apagan.
- **Editores FM · DX7 y D-50** (`styles/fm-la-editors-v59.css`): los recuadros de operador (OP 1–6, PITCH EG, LFO, datos de voz) y los bloques del D-50 (tono, LFO · EQ · CHORUS, WG, TVF, TVA) tienen fondo gris neutro. Los campos oscuros y los botones contrastan mejor.

## v58 — VINTAGE verde en STAGE, azul de vuelta en STUDIO DARK y barra superior de colores

- **VINTAGE · STAGE**: las teclas se encienden en **verde** (lámparas, LEDs, pads de programa, interruptores PIANO / SYNTH / ORGAN, acentos). Los colores de lámpara son tokens (`--vt-lamp`, `--vt-lamp-hi/lo/edge/glow/core/shine/ink/ink2/fil` en `vintage/vintage-base.css`): verde en STAGE, ámbar en STUDIO DARK. Chasis y franjas siguen rojos.
- **VINTAGE · STUDIO DARK**: fondos y ambientación recuperan el azul pizarra (chasis, paneles, franjas de título, barra de estado, pozos del synth). Los botones siguen en ámbar y sin azul.
- **Barra superior con un color por botón** (`styles/nav-colors-v58.css` + bloque final de `vintage/vintage-palette.css`), distinto según el estilo:
  - MODERNO: icono y subrayado (tenues si el botón no está activo). PERFORM usa el LED del tema (rojo en STAGE, azul en STUDIO DARK), PIANO ámbar, SYNTH cian y ORGAN violeta.
  - VINTAGE: teclas de plástico con lámpara propia. PERFORM usa la lámpara del tema (verde / ámbar), PIANO marfil, SYNTH la otra lámpara (ámbar / verde) y ORGAN rojo; el activo se enciende entero.
- TRANSPOSE / OCTAVE SHIFT siguen con su diseño moderno.

## v57 — VINTAGE con paleta propia (sin azules)

- **CSS propio de VINTAGE** (`webui/src/styles/vintage/`): `vintage-base.css` (antes `vintage-v56.css`: forma de fondos, knobs, faders, botones, pantallas, medidores y teclado) y `vintage-palette.css` (nuevo: paleta). Las reglas de bancos A/B y slots vacíos, que valen para los dos estilos, pasan a `styles/programs-v56.css`.
- **Sin matices azules en VINTAGE**: las teclas encendidas ya no muestran LED, brillo ni subrayado azul; el LED de una tecla encendida es un filamento oscuro. Pestañas, selección, foco, valores de los knobs, interruptores PIANO / SYNTH / ORGAN (ahora teclas de lámpara ámbar), etiquetas de capa L1–L5, chips de sección y barra de estado pasan a ámbar, arena o grafito cálido. En STUDIO DARK, chasis y paneles vintage pasan de azul pizarra a grafito cálido; STAGE conserva su rojo.
- **Teclas de programa en VINTAGE**: número en ámbar tenue (antes azul), barra inferior neutra, foco ámbar; la tecla activa sigue siendo una lámpara ámbar.
- **TRANSPOSE / OCTAVE SHIFT sin cambios en VINTAGE**: se quita su display de 7 segmentos (`views/shared/Master.tsx` vuelve al número normal) y conservan exactamente el diseño moderno en ambos temas.
- MODERNO no cambia.

## v56 — Estilo de interfaz intercambiable (VINTAGE) y STAGE vuelve a rojo

- **ESTILO DE INTERFAZ** (SETTINGS › PANTALLA, `store/uiStyle.ts`, `views/settings/StylePanel.tsx`): aparte del tema de color. GENERAL MODERNO / VINTAGE y un interruptor por parte: FONDOS, KNOBS, FADERS, BOTONES · LEDS, PANTALLAS, MEDIDORES, TECLADO. Se guarda en el equipo (como el tema) y se aplica antes del primer pintado como `<html data-ui-PARTE>`.
- **VINTAGE** (`styles/vintage-v56.css`, `assets/vintage/*.svg`), tomado de `improveRef/UI_design` y adaptado: grano en chasis y paneles, metal cepillado en la cabecera, tornillos, títulos de panel en franja; knob negro estriado con escala impresa y encoder metálico en los knobs grandes; tapa de fader metálica con escala; teclas de plástico que se iluminan en ámbar y LEDs de lámpara; números de 7 segmentos (`ui/SevenSeg.tsx`: programa, TRANSPOSE, OCTAVE), rejilla de barrido y selectores con texto de pantalla; medidores por segmentos; teclado marfil. No se copiaron fuentes, colores fijos ni el JS de la demo. Las drawbars no cambian.
- **16 programas precargados** (`StageApp.h` `kProgramSlots = 16`, `StageApp.cpp`, `ProgramRoutes.cpp`, `views/shared/Programs.tsx`): PROGRAM MEMORY muestra dos bancos (A 01–08, B 09–16) en la misma cuadrícula de 2 × 4. Al arrancar, un banco de 8 se amplía a 16 sin tocar los 8 existentes (copia previa en `programs_8slots_backup.json`) y los slots 9–16 quedan **vacíos** (`{"empty": true}`). Un slot vacío no cambia el sonido al pulsarlo (pad, MIDI Program Change o mapeo `programSlot09–16`) y se llena con STORE. Los samples de los 16 programas se precargan en segundo plano y quedan fijos en RAM; un programa guardado después del arranque también fija sus capas. Importar acepta bancos de 16 y de 8.
- **STAGE rojo otra vez** (`styles/theme.css`): chasis, selección y LEDs rojos como antes de v51. STUDIO DARK queda igual. Los acentos de controles ahora salen de `--accent-ui`, `--accent-soft-ui` y `--accent-rgb` (rojo en STAGE, azul en STUDIO DARK).

## v55 — Pantallas unificadas, nombres sin recortar y limpieza de CSS

- **Pantallas tipo LCD retroiluminado** (`styles/lcd-v55.css`): LCDs de PERFORM, piano, órgano, patch del synth, DX7, osciloscopio, filtro, envolventes, LFO, EQ, tempo y el LCD del buscador comparten un mismo panel (primero se probó verde-amarillo claro; en v55.1 se volvió a la pantalla oscura con matices verde oscuro y trazo verde claro con brillo suave), retícula de puntos y bisel. Las líneas de las gráficas siguen siendo vectoriales. La fuente de píxeles de PERFORM se mantiene.
- **Nombres sin "…"** (`ui/FitText.tsx`): el nombre del patch del synth, el modelo del órgano, el banco del piano, los 8 pads de PROGRAM MEMORY y los nombres sin alfabeto de píxeles reducen su tamaño para caber; solo recortan si ni al tamaño mínimo caben.
- **CSS sin uso eliminado**: todas las reglas `.view--synth-studio` y `studio-*` sin componente en `studio-redesign.css` (≈210 líneas).

## v54 — Nuevo buscador, polifonía D-50, editores más grandes y pantalla de carga

- **Buscador (`browser/SoundBrowser.tsx`, `browser/browser.css`) reestructurado**: cabecera con secciones, búsqueda (`/`), contador, orden y 3 vistas (lista / por categoría / tarjetas); barra rápida con origen, ★ favoritos, ⟲ recientes, filtros activos como chips y LIMPIAR; panel EXPLORAR con categorías en mosaico de color, cartuchos, colecciones, motor y etiquetas; tabla con columnas ordenables (#, NOMBRE, CATEGORÍA, ORIGEN; segundo clic invierte); inspector con LCD, favoritos, etiquetas, alcance y botón CARGAR fijo con ◀ ▶ para cargar anterior/siguiente; pie con EN USO y PRE-ESCUCHA.
- **D-50: polifonía según las voces configuradas**. PicoFaceD5 acepta `D5_UPPER_SLOTS/D5_LOWER_SLOTS` (32 por capa en la app) y `Patch::set_polyphony`; el motor reparte el máximo de voces de AJUSTES entre las capas de synth activas (1–32 notas por parte). Antes WHOLE se limitaba a 16 notas. El medidor de voces cuenta las voces D-50 reales. Prueba: `d50_polyphony_v54`.
- **Editores DX7 y D-50** escalan con la altura disponible (container query `srk-editor`, unidades `cqh`) y ocupan el espacio vacío sin desbordar de 1024×640 a 1920×1200.
- **Pantalla de carga nativa** (`src/app/SplashScreen.*`): ventana propia con progreso de arranque; la ventana principal se crea invisible y solo se muestra cuando la UI ya está pintada y conectada (`__liveStageReady`, respaldo de 15 s). Desaparecen la ventana negra pequeña y la ventana grande vacía. Solo Windows con ventana nativa; `--headless`/`--browser` no la muestran.

## v53 — Drawbars estilizadas

- ORGAN y PERFORM: ranura fina hundida (surco de 4 px; el área táctil mantiene su ancho), varilla cromada delgada y tapas tipo *tip* de órgano (redondeadas, brillo lateral y línea grabada) en marrón/blanco/negro.
- Escala 0-8 en mono pequeña: los números activos se aclaran y el nivel actual se marca en el acento azul.
- Pozo con gradiente suave y separador tras 5⅓' (subarmónicos | resto); lectura como chip redondeado.
- La altura de la tapa es la variable CSS `--db-cap` (30 px ORGAN, 20 px PERFORM); `controls.tsx` la usa para posicionar tapa y varilla. Corrige que en PERFORM la tapa de 18 px no llegara al fondo (la fórmula restaba 28 px fijos).
- Estilos en `pigments-v51.css` (sección v53), solo presentación.

## v52 — FUENTE arriba a todo el ancho y aviso DSP sin parpadeo

- **SYNTH · FUENTE · FILTROS · AMP** (`styles/synth-rack.css`, bloque v52): la página pasa de tres columnas a dos mitades.
  - **Mitad superior: FUENTE** a todo el ancho; OSC A = pantalla del oscilador a la izquierda y los grupos (MEZCLA, PULSO, AFINACIÓN…) a la derecha; OSC B · C en tres columnas (mezcla, B, C); UNISON con los 6 knobs en una fila.
  - **Mitad inferior: FILTROS | AMPLIFICADOR** lado a lado. FILTROS = tipo, pantalla y knobs a la izquierda, envolvente del filtro a la derecha; FILTRO 2 y WAVESHAPER lado a lado. AMPLIFICADOR = gráfica a la izquierda, faders A D S R y knobs a la derecha, MOTOR · ENV AMP debajo a todo el ancho.
  - Sin scroll a 960×600, 1280×720 y 1920×1080 en OSC A, OSC B · C, UNISON, FILTRO 1 y FILTRO 2.
- **Aviso DSP** (`layout/Shell.tsx`): con la barra de estado oculta, la barra crítica inferior aparecía y desaparecía con cada pico momentáneo de carga (el pico del motor decae despacio y un solo callback lento lo mantiene por encima del 90 % 1-3 s). Ahora solo aparece si la carga media se mantiene ≥ 85 % durante 2 s o el pico ≥ 90 % durante 5 s, y una vez visible se queda 8 s. Los cortes reales siguen avisándose al instante con XRUN. El color ámbar / rojo de DSP en la barra de estado sigue la misma regla.
- **Validado** (instancia de prueba, perfil scratch): `tsc -b`, `npm test` 65/65, `layout-audit` 450/450, `v323-smoke` 17/18 (el fallo antiguo); con la barra de estado oculta, 10 s sin que aparezca la barra crítica (carga de la máquina de prueba ≈ 1 %: los picos del equipo del usuario no se reprodujeron aquí).

## v51 — Acento azul, lenguaje de editor moderno, tempo y medidor MASTER

- **Análisis de la referencia (editor de sintetizador moderno, tipo Pigments):**
  - paneles gris grafito planos, separados por huecos y cambios de tono, sin biseles marcados;
  - knobs con tapa mate grande y arco de valor fino separado de la tapa; jerarquía: tapa clara para el parámetro principal de cada bloque, tapa oscura para el resto;
  - lecturas como «chips» redondeados con el valor en color; etiquetas claras bajo el knob;
  - cabeceras de sección con encendido y selector ‹ ›; pestañas de categoría con barra de color superior; banda de fuentes de modulación con color por categoría (ya existía en la columna MODULACIÓN);
  - un solo acento frío (azul / cian) para valores, arcos y selección.
- **Rojo → azul** (`styles/theme.css`, `styles/studio-redesign.css`, `styles/components.css`, `styles/views.css`): chasis azul profundo en STAGE; selecciones, LEDs, programa activo, capa seleccionada, módulo encendido, barras de progreso y acento general en azul, en STAGE y STUDIO. El rojo queda solo para peligro (PANIC, borrar) y para el clip de los medidores. Las tokens `--red` / `--red-hi` conservan el nombre pero ahora son azules.
- **Knobs, lecturas y pestañas** (`styles/pigments-v51.css`): arco fino azul / color de sección, tapa clara en el primer knob de cada grupo y en los volúmenes de cabecera, oscura en los demás; lecturas en chip redondeado; pestañas (también las del SYNTH) con barra de color superior.
- **Teclas de programa:** teselas planas con el número arriba, el nombre en dos líneas y una barra inferior que se enciende (azul activo, ámbar parpadeante en STORE, cian al cargar). `Programs.tsx` conserva `.pad__text`.
- **Tempo global** (`layout/Shell.tsx`): nuevo módulo `[−] [LCD: TEMPO · INT/EXT, valor, LED que late al tempo] [+] [TAP / EXT]`. − / + cambian 1 BPM (Shift: 10) y se desactivan con MIDI Clock externo. Se sigue pudiendo escribir el valor y usar TAP.
- **Medidor MASTER** (`ui/controls.tsx` `Meter`): el degradado verde → ámbar → rojo se estiraba sobre la parte encendida, así que con nivel bajo el final se veía amarillo y rojo. Ahora usa la misma escala fija de dBFS que los demás medidores (−48…+6 dB: verde hasta −12, ámbar hasta −3, rojo por encima). Comprobado con una nota suave: solo verde.
- **Validado** (instancia de prueba, perfil scratch): `tsc -b`, `npm test` 65/65, `layout-audit` 450/450 (STAGE y STUDIO), `v323-smoke` 17/18 (el fallo antiguo); capturas de PERFORM, PIANO, SYNTH, ORGAN, FX y PERFORM en STUDIO.

## v50 — Frontal de hardware (análisis de referencias)

- **Análisis de las referencias** (cuatro interfaces de sintetizador y efectos):
  - *Editor de software oscuro (tipo Massive X):* gris carbón mate, separadores de 1 px, knobs pequeños de tapa clara con puntero oscuro y el color reservado para el estado y la modulación.
  - *Editor de software oscuro (tipo Pigments):* jerarquía con dos tipos de knob (tapa clara = parámetro principal; tapa oscura + arco de color = secundario o modulado), cabeceras de sección con botón de encendido, pestañas con color por categoría y banda de fuentes de modulación con mini-pantallas.
  - *Rack de pedales y amplificadores (tipo Mixbox):* cada módulo con su propio frontal (material, color, serigrafía), knobs físicos y realismo táctil.
  - *Emulación de hardware (tipo Synthage):* chasis negro, knobs con anillo de LEDs segmentado, teclas de goma retroiluminadas (gris apagadas, color encendidas), LCD central y pulsadores numéricos de programa.
  - **Lo que se aplica** (la app debe emular un sintetizador real): encoders con anillo de LEDs, tapas de aluminio claro (legibles como en los editores), teclas de goma retroiluminadas y pulsadores de programa con tira de nombre. Se mantienen el chasis, las pantallas LCD/OLED y los colores de sección existentes.
- **Knobs** (`ui/Knob.tsx`, `styles/hardware-v50.css`): encoder con anillo de 21 LEDs segmentados en el color de la sección, falda de goma moleteada y tapa de aluminio claro con muesca oscura. Misma interacción.
- **Teclas** (botones, pestañas, segmentados, interruptores): goma gris neutra; encendida, la tecla se retroilumina en el color de la sección (antes, solo borde de color).
- **Teclas de programa (PROGRAM MEMORY):** pulsador cuadrado de goma con el número, que se retroilumina en el programa activo (ámbar parpadeante en STORE, cian al cargar), y a su lado una tira de nombre tipo LCD de dos líneas (`Programs.tsx`: el nombre va en `.pad__text`).
- **Paneles:** frontal con luz superior y sombra inferior; títulos con más espaciado (serigrafía).
- **Validado** (instancia de prueba, perfil scratch): `tsc -b`, `npm test` 65/65, `layout-audit` 450/450 (STAGE y STUDIO), `v323-smoke` 17/18 (el fallo antiguo); capturas de PERFORM (también en STORE), PIANO, SYNTH, ORGAN y FX.

## v49 — Acabado de instrumento, dos tipografías y centrado

- **Tipografías** (`styles/theme.css`, `styles/fonts.css`, `styles/pro-console.css`, `ui/EqScreen.tsx`): solo **Barlow Semi Condensed** (interfaz y frases) y **JetBrains Mono** (valores, LCD, OLED). Se quitan Barlow de ancho normal (textos de ayuda), Cascadia Mono (nombre del programa y voces DX7) y la monoespaciada del sistema en la pantalla del EQ. Comprobado en las 8 vistas: solo esas dos familias en texto visible.
- **Knobs** (`ui/Knob.tsx`, `styles/instrument-v49.css`): tapa mecanizada con moleteado, escala impresa de 11 marcas, arco de valor con halo e indicador corto sobre la cara. Misma interacción (arrastre, rueda, teclas, doble clic, escribir valor).
- **Faders:** ranura hundida con escala a los lados, relleno fino con brillo y tapa de consola con línea índice; también en las envolventes del SYNTH.
- **Botones, pestañas, segmentados e interruptores:** tecla en relieve con LED en forma de píldora; encendida toma el color de la sección. Los diálogos usan la misma tecla (antes, tapas negras antiguas).
- **Teclas de programa (PROGRAM MEMORY):** relieve con tira de luz superior (sección / ámbar al guardar / cian al cargar).
- **Centrado:** SYNTH · AMPLIFICADOR agrupa faders y knobs en un bloque centrado (los 4 knobs en una fila bajo los faders, antes rejilla 2×2 estirada a todo el ancho); el knob DRIVE del filtro y las filas sueltas de knobs en PIANO / ORGAN / FX / PERFORM quedan centrados.
- **Validado** (instancia de prueba, perfil scratch): `tsc -b`, `npm test` 65/65, `layout-audit` 450/450 (STAGE y STUDIO, 5 tamaños), `v323-smoke` 17/18 (el fallo antiguo), capturas de PERFORM, PIANO, SYNTH, ORGAN, FX, SETTINGS y un diálogo.

## v48 — Motor D-50 por capa, FM en una página y columna lateral repartida

- **Error 310 en el buscador de SYNTH** (`views/synth/SynthView.tsx` `SoundPage`): algunos hooks de React se llamaban dentro de un `||` y no siempre se ejecutaban; al cargar un preset con otro estado (FILTRO 2, OSC B·C, UNISON) React fallaba con el error #310. Ahora se llaman siempre.
- **GLOBAL y MODULACIÓN** (`styles/synth-rack.css`): la columna lateral es algo más ancha (212 px) y los knobs, valores y fuentes de modulación se reparten en todo el alto libre en lugar de amontonarse arriba.
- **FM · DX7 en una página:** **DX7 · VOZ Y OPERADORES** reúne voz, afinación, salida, datos globales, PITCH EG, LFO y los 6 operadores; desaparece la pestaña OPERADORES (3 pestañas en total). Cabe sin scroll a 960×600, 1280×720 y 1920×1080.
- **D-50 en lugar de LA · MT-32** (`data/constants.ts`, `src/core/WorkstationHost.cpp`, `src/app/routes/Dx7Routes.cpp`, `views/synth/D50Library.tsx`):
  - el motor 6 se llama **D-50**; al elegirlo, la capa carga un patch INIT del D-50 (`SonusDSP::d50InitPatch()`, compartido con `D50::initPatch()`);
  - `/api/synth/d50/load` y `/api/synth/d50/init` aceptan `layer`: la lista del D-50 carga el patch solo en esa capa. Sin `layer` se comportan como antes (sonido completo desde la LIBRERÍA);
  - se quita el selector TIMBRES MT-32 / PATCHES D-50. Munt no cambia: una capa antigua con timbre MT-32 sigue sonando y la página lo avisa.
- **Validado** (instancia de prueba, perfil scratch): `npm test` 65/65, `tsc -b`, `layout-audit` 450/450 (STAGE y STUDIO), `v323-smoke` 17/18 (el mismo fallo antiguo), `tests/v47_d50_single.cpp` y `tests/v45_d50_native.cpp` OK; escenario v48 (INIT al elegir D-50, patch solo en la capa B, pestañas, sin scroll, buscador sin errores) a 1280×720, 1600×900 y 1920×1080. No se ha comprobado el sonido de oído.

## v47 — SYNTH en 3 páginas y GLOBAL en la columna lateral

- **Títulos legibles** (`styles/synth-rack.css`): los títulos de los recuadros (por ejemplo **3 · AMPLIFICADOR**) se dibujaban sobre el borde superior y la línea los cruzaba; ahora van dentro del recuadro, en su primera línea.
- **GLOBAL · A–D en la columna lateral** (`views/synth/ModPanel.tsx` `SideGlobal`): macros, GAIN, BRIGHT, PAN, TUNE, WHL CUT / WHL AMP y medidores PB / MW quedan siempre a la vista debajo de las capas; ya no hay que entrar en una pestaña. Las fuentes de MODULACIÓN pasan a una rejilla de 3 columnas para que la columna entera quepa sin desplazarse.
- **SUSTRACTIVA y WAVETABLE en 3 pestañas** (`views/synth/SynthView.tsx`):
  - **FUENTE · FILTROS · AMP:** tres columnas en el orden de la señal, cada una con sub-pestañas (OSC A / OSC B · C / UNISON; FILTRO 1 / FILTRO 2 · SHAPER) y LED cuando la sección está en uso;
  - **EXPRESIÓN · MOD · SEQ:** LFO A–D + matriz, expresión + MODE · GLIDE y secuenciador compacto;
  - **INSERTS / EQ** sin cambios.
  - DX7, MT-32 y D-50 conservan su página de voz y su editor, y comparten las dos últimas pestañas.
- **D-50: un solo motor** (`src/app/routes/Dx7Routes.cpp`, `src/app/D50Import.*`, `views/synth/D50Library.tsx`):
  - el patch se toca siempre nativo (PicoFaceD5); se quita el modo **TIMBRES MT-32** (el campo `mode` de `/api/synth/d50/load` se ignora). Munt y los timbres MT-32 no cambian;
  - **cartuchos:** cada carpeta con un `.syx` es un cartucho con su nombre; los bancos repetidos (la copia en `roms/mt32`) aparecen una vez;
  - **INSTALAR .SYX / INSTALAR CARPETA** → `POST /api/synth/d50/install` (cartucho de usuario en `<datos>/roms/d50/<nombre>/`; no reemplaza uno existente; valida que sea un volcado DT1 del D-50);
  - **INIT** → `POST /api/synth/d50/init`; **GUARDAR…** → `POST /api/synth/d50/save` (posición 11–88 y nombre, en un cartucho de usuario; los de `roms/` del proyecto nunca se escriben). `D50::writeBank` genera el volcado DT1 (lectura y escritura idénticas byte a byte en los 5 cartuchos).
- **D-50: sonido** (`src/dsp/D50Engine.cpp`), comparado con fm1-d50 (`improveRef`, el mismo PicoFaceD5):
  - remuestreo 32 kHz → tarjeta con sinc Kaiser de 32 coeficientes en lugar de Hermite + paso bajo de 14 kHz. Medido con una sierra limitada en banda: plano hasta 12,5 kHz (antes −3,6 / −4,4 dB) e imágenes > 16,5 kHz a −65 / −75 dB (antes −35 / −45 dB);
  - pitch bend con el rango del patch (pb[26]), aftertouch del canal y **Hold Mode** del patch en SPLIT / SEPARATE, como el firmware y fm1-d50.
- **Títulos dentro del recuadro** también en los bloques de D-50 EDIT y en los operadores DX7.
- **Validado** (instancia de prueba, perfil scratch): `tests/v47_d50_single.cpp` (INIT a 440,3 Hz, bender con rango del patch, Hold Mode, imágenes 3,3e-5, ida y vuelta de bancos) y `tests/v45_d50_native.cpp` OK; API de INIT / GUARDAR / INSTALAR probada; `npm test` 65/65; `layout-audit` 480/480 en STAGE y STUDIO (ahora comprueba también que la columna lateral no tenga scroll); capturas a 960×600, 1280×720 y 1920×1080 con SUSTRACTIVA, WAVETABLE, FM · DX7 y LA · MT-32; `v323-smoke` 17/18 (el fallo «VELOCITY sobre RESO» ya fallaba desde v39).

## v46 — Buscador sin voces de motor, PERFORM ampliado y textos legibles

- **Buscador general del synth** (`browser/providers.ts`, `browser/ModuleBrowsers.tsx`): solo patches de fábrica, editados y de usuario. Las voces DX7, los timbres MT-32 y los patches D-50 se buscan únicamente en su motor (**SYNTH → FUENTE** de una capa FM · DX7 o LA · MT-32). Desaparecen la sección VOCES POR CAPA y los botones DX7 · CARTUCHOS / MT-32 · ROMS del buscador.
- **PERFORM · capas del piano** (`views/shared/PianoLayers.tsx`, `styles/perform-v46.css`): las cinco capas llenan la columna y cada una tiene **LEVEL, GAIN, PAN, OCT y SEMI**. GAIN y PAN salen de QUICK EDIT. La página PIANO no cambia.
- **PERFORM · MASTER** (`views/shared/Master.tsx`):
  - teclas de módulo PIANO / SYNTH / ORGAN con el color del módulo, franja LED y estado ON / OFF (mapeables por MIDI / OSC);
  - TRANSPOSE / OCTAVE SHIFT con ventana LCD (valor, unidad y barra de posición); doble clic en la ventana vuelve a 0;
  - el título OUTPUT queda dentro de su recuadro.
- **Program pads:** el nombre ocupa hasta dos líneas en vez de cortarse.
- **Textos legibles** (`styles/ui-fixes-v46.css`, `synth-rack.css`), detectados con una auditoría de texto contra el borde:
  - los valores de los knobs del SYNTH ya no tocan su caja;
  - la ayuda ANALOG / DIGITAL de la envolvente de filtro se lee completa en dos líneas;
  - ENSEMBLE CHORUS del órgano mantiene sus 6 knobs en una fila (a 960 px VOICES quedaba cortado).
- **Validado** (instancia de prueba, perfil scratch): `npm test` 65/65; `layout-audit` 530/530 en STAGE y STUDIO; capturas a 960×600, 1280×720 y 1920×1080.

## v45 — SYNTH con páginas compuestas y D-50 nativo

- **Menos pestañas, menos huecos** (`views/synth/SynthView.tsx`, `styles/synth-rack.css`). De 10 pestañas se pasa a 6: **FUENTE** · **FILTROS** · **AMP · EXPRESIÓN** · **MODULACIÓN** · **SEQ · GLOBAL** · **INSERTS / EQ**.
  - FUENTE incluye AFINACIÓN y UNISON junto al oscilador.
  - FILTROS incluye la envolvente de filtro en el recuadro que quedaba vacío.
  - AMP · EXPRESIÓN reúne la envolvente de amplitud, la expresión y MODE · GLIDE.
  - MODULACIÓN pone los LFO y la matriz lado a lado.
  - SEQ · GLOBAL apila el secuenciador y el bloque GLOBAL.
  - Las pestañas guardadas antiguas abren la página que ahora las contiene.
- **DX7 / MT-32 / D-50:** la primera página reúne motor, afinación, voz o lista, salida, expresión y MODE · GLIDE, así que estos motores tienen 5 pestañas.
- **D-50 nativo** (`src/dsp/D50Engine.*`, `third_party/picofaced5`, GPL-3.0). El motor LA del proyecto PicoFaceD5 queda integrado como modo D-50 de **LA · MT-32**: patch completo (Upper + Lower, key modes, chorus, EQ, reverb), remuestreado de 32 kHz a la frecuencia del motor. Munt no se modificó.
  - Nueva **D-50 EDIT** (`views/synth/D50Editor.tsx`).
  - La lista D-50 tiene selector **D-50 NATIVO / TIMBRES MT-32** y marcas **PCM / PCM · MUDO**.
  - Nuevas rutas `/api/synth/d50/status` y `/api/synth/d50/edit`.
  - El patch se guarda en el Program (`d50Patch` en hex).
- **ROMs de ondas D-50:** se buscan en `roms/d50` (instalación y datos de usuario) y se comprueban por CRC32. No se incluyen; sin ellas las parciales PCM quedan mudas. Con el banco de ejemplo, 51 de 64 patches suenan sin ROM (prueba `tests/v45_d50_native.cpp`).
- **Validado** con la instancia de prueba (perfil scratch):
  - `npm test` 65/65;
  - `layout-audit` 500/500 en STAGE y STUDIO;
  - todas las páginas sin scroll a 960×600 y 1280×720 con SUSTRACTIVA, WAVETABLE, DX7, MT-32 y D-50;
  - `v323-smoke` 17/18 (el fallo «VELOCITY no se suelta en RESO» viene de antes de v45: desde v39 RESO admite fuentes por voz).
  - `synth-library-smoke` y `synth-v31-smoke` no se pudieron ejecutar: buscan presets que ya no están en el banco de 128.
  - Sin ROMs del D-50 ni del MT-32 en este equipo, y el sonido no se probó de oído.

## v44 — SYNTH reestructurado: una pantalla por página, sin scroll

- **Nueva estructura** (`views/synth/SynthView.tsx`, `styles/synth-rack.css`):
  - barra de patch en una fila;
  - columna lateral con las capas A–D, COPY / PASTE y las fuentes de modulación arrastrables;
  - 10 pestañas a lo ancho del editor.
- **Pestañas:** FILTROS / ENV se divide en **FILTROS** (filtro 1, filtro 2, waveshaper) y **ENVOLVENTES** (filtro y amplificador, cada uno con su motor ANALOG / DIGITAL). **GLOBAL** pasa a ser una pestaña y ya no empuja el editor hacia abajo. Se quitaron los encabezados de página repetidos.
- **DX7 / MT-32:** FUENTE pasa a ser **DX7 / VOZ** o **MT-32 / VOZ**, y el editor completo pasa a **OPERADORES** (los 6 operadores a la vez) o **PARCIALES**. El motor msfa / Munt no se tocó.
- **Controles más compactos solo en el SYNTH:** knobs de 30 px, botones y campos de 24 px, mediante tokens locales. El estilo universal (`controls.css`) no cambia.
- **Sin scroll** en ninguna página. Verificado:
  - 960×600, 1280×720 y 1920×1080, temas STAGE y STUDIO;
  - motores SUSTRACTIVA, WAVETABLE (con OSC B y C activos), DX7 y MT-32 (editor de parciales con INIT SAW; sin ROMs en este equipo);
  - `layout-audit` 650/650, que ahora exige que cada página del SYNTH quepa sin desplazamiento.
- Scripts actualizados a las clases nuevas: `layout-audit`, `v323-smoke`, `synth-v31-smoke` y `synth-library-smoke`. Los smoke no se ejecutaron.

## v43 — Controles unificados, cabecera limpia y PERFORM sin KEYZONES

- **Una sola familia de controles** (`styles/controls.css`, cargada la última): knobs de arco con tapa plana, botones de fila con punto LED (`.hwbtn`, `.btn`, `.icon-btn` con la misma caja), interruptores LED, segmentados, pestañas, campos, faders de pista fina con relleno, drawbars planos, sliders, pads de programa y rocker de transposición. Las reglas de controles exclusivas del SYNTH en `studio-redesign.css` se retiraron (quedan solo sus tamaños). Paneles sin textura de aluminio.
- **Tempo global rehecho** (`layout/Shell.tsx`, `layout/LiveAlerts.tsx`): una cápsula `[• 120 BPM | EXT | TAP]` con pulso, campo editable y botones integrados.
- **PANIC discreto:** contorno gris, rojo solo al pasar el puntero; verde / rojo para confirmación o fallo.
- **Cabecera:** se quitó el botón de tema (el aspecto se cambia solo en **SETTINGS → PANTALLA**) y el botón **KEYS** (el teclado en pantalla se abre con **TECLADO** en la barra de estado).
- **PERFORM:** se quitó el mapa KEYZONES de la columna PIANO; las cinco capas ocupan su altura. KEYZONES sigue en **PIANO → KEYZONES**.
- **Espaciado:** filas de capa con 3 px de relleno vertical (en PIANO a 720 px las cinco caben sin scroll).
- Validado con la instancia de prueba (perfil scratch): PERFORM, PIANO, SYNTH (8 pestañas), ORGAN, FX y SETTINGS a 960×600, 1280×720 y 1920×1080 en STAGE y STUDIO; sin recortes horizontales; `layout-audit` 600/600.

## v42 — Navegación de módulo arriba, presets del synth y buscador por secciones

- **Barra de secciones del módulo arriba** (`views/shared/ModuleTabs.tsx`, `styles/views.css`): EDITOR · KEYZONES · FX RACK · LIBRERÍA de PIANO, SYNTH y ORGAN pasan de una columna lateral a una barra superior (nombre del módulo, pestañas, enlaces y medidor OUT). La única barra lateral es la de la aplicación.
- **Gestor de presets del synth** (`views/synth/PresetManager.tsx`, botón **PRESETS** en la barra del patch): crear (sonido actual como preset nuevo, o nuevo desde cero con dos clics), editar (cargar y editar → guardar cambios), renombrar, duplicar y borrar con confirmación. Usa los endpoints existentes; sin cambios en C++.
- **Buscador del synth en dos secciones** (`browser/SoundBrowser.tsx`, `browser/model.ts`, `browser/providers.ts`): **PATCHES** (synth completo) y **VOCES POR CAPA** (DX7 / MT-32), con la capa destino junto a las pestañas, agrupación y filtro por **cartucho / banco** (`group`) y sin insignias repetidas en cada fila.
- **Lecturas de valor de ancho fijo** (`ui/ValueReadout.tsx`): cada recuadro mide lo que ocupa el texto más ancho de su parámetro y no cambia al girar. Comprobado: CUTOFF de 40 Hz a 18 kHz mantiene 61,6 px; ninguna lectura recortada en PERFORM, PIANO, SYNTH, ORGAN y FX a 960×600 y 1920×1080.
- **SYNTH menos cargado:** la columna GLOBAL se puede plegar (empieza plegada en lienzos estrechos; la elección se recuerda) y, plegada, las macros pasan a la barra MOD. Más separación entre knobs, etiquetas, títulos y textos.

## v41 — SYNTH: rediseño avanzado del workspace (solo presentación)

Etapa exclusivamente visual sobre la página SYNTH. Mismos parámetros, mismos IDs y rangos, mismos callbacks, arrastre de modulación, matriz, mapeos MIDI / OSC y motores. No se tocaron el backend C++, el DSP, EngineStore ni la API. Los editores DX7 (msfa / Dexed) y MT-32 (Munt) y sus navegadores conservan su funcionamiento. Capturas: [ui-redesign/synth-before/](ui-redesign/synth-before/) y [ui-redesign/synth-after/](ui-redesign/synth-after/).

### Estructura (`views/synth/SynthView.tsx`, `views/synth/ModPanel.tsx`)
- **Barra de patch compacta:** patch, navegador, favorito, guardar, INIT PATCH y el volumen del synth (0–100) a la derecha.
  - Los 6 knobs globales (GAIN, BRIGHT, PAN, TUNE, WHL CUT, WHL AMP) pasaron a la columna GLOBAL.
- **Pestañas de capa A–D:** motor, rango de teclas, LEVEL 0–100 (nuevo, solo lectura), medidor de salida y GAIN si no es 0 dB.
- **Columna GLOBAL (capas A–D),** antes el riel de modulación:
  - MACROS 1–4 con su asa de arrastre ⠿;
  - SALIDA con los controles globales;
  - medidores PB / MW.
  - Así lo global y lo de la capa quedan separados a la vista.
- **OSCILADOR unificado:** el antiguo card FUENTE se fusionó en el OSCILADOR.
  - Cabecera: motor (4 botones en fila), forma de onda / wavetable con IMPORTAR, y descripción de una línea.
  - Debajo: pantalla grande y clusters de knobs.
  - Los motores DX7 / MT-32 mantienen FUENTE + voz + SALIDA, porque no tienen filtro.
- **FILTRO 1 a la derecha del oscilador:**
  - DRIVE se movió aquí desde SALIDA (es saturación a la entrada del filtro).
- **Fila de envolventes:** ENVOLVENTE DE FILTRO y AMPLIFICADOR.
  - LEVEL, PAN y GAIN de la capa se movieron del card SALIDA a AMPLIFICADOR.
  - Las gráficas son más anchas y muestran retícula y nodos A / D / S.
- **Barra MOD encima del deck:** todas las fuentes en una fila, agrupadas LFO · control · por voz.
  - Mismos chips, colores y datos de arrastre que el riel anterior.
  - El LFO propio de la capa se resalta (`is-mine`).
- **Deck contextual:** pestañas subrayadas (OSC B·C / EDITOR DX7 / EDITOR MT-32, FILTRO 2-ENV, LFO, MATRIZ, EXPRESIÓN, VOICE, SEQ, INSERTS).

### Familia de controles del SYNTH (`styles/synth-workspace.css`, sección "v41 SYNTH digital workspace")
- **Superficies:** planas y oscuras.
  - Sin mejillas de madera, tornillos, metal cepillado ni placas en los títulos.
  - Cada card lleva un borde superior fino del color de su etapa: fuente ámbar, filtro cian, amplificador verde y modulación violeta.
- **Knobs:**
  - arco continuo del valor desde su origen (`ui/Knob.tsx`: `knob__track` / `knob__arc`, ocultos fuera del SYNTH);
  - tapa plana y puntero.
  - Los anillos de modulación siguen fuera del arco (radio 38,6), así el valor base y el rango modulado no se confunden.
- **Segmentados, pestañas, selects y botones INIT:** planos; el activo se rellena con el color de la etapa.
- **Faders ADSR:**
  - pista fina con relleno del color de la etapa y tapa plana;
  - la escalera de LEDs se oculta en el SYNTH.
- **Densidades:**
  - a 960×600 las pestañas de capa pasan a dos líneas, sin truncar;
  - la barra MOD oculta subtítulos y puntos para caber en una fila;
  - en WAVETABLE el oscilador se ensancha y los clusters espectral / fase ponen el selector sobre los knobs.

### Componentes universales
- `ui/Knob.tsx`: dos `<path>` nuevos dentro del SVG.
  - Ocultos por defecto en `components.css`.
  - PIANO, ORGAN, PERFORM y FX / MIX se ven igual que antes (verificado con capturas).
- `ParamKnob`, `Fader`, `Segmented` y `ValueReadout` no cambiaron de comportamiento ni de API.

## v41 — Rediseño profesional, etapa 1 (solo presentación)

Etapa exclusivamente visual. No se tocaron el backend C++, el motor, EngineStore, endpoints, IDs / rangos / valores de parámetros, MIDI / OSC / mapping, guardado ni formatos. Pruebas y capturas: [VISUAL_VALIDATION.md](VISUAL_VALIDATION.md). Tokens y componentes: [DESIGN_SYSTEM.md](DESIGN_SYSTEM.md).

### Navegación en tres niveles (`layout/Shell.tsx`, `ui/NavIcons.tsx`)
- **Barra superior:** solo los instrumentos PERFORM · PIANO · SYNTH · ORGAN.
  - Pestañas grandes con icono SVG propio y el color de su sección (piano ámbar, synth cian, órgano coral).
  - Se conservan la marca, TEMPO / EXT / TAP, PANIC, los avisos (muestras que faltan, RECUPERAR), el tema y KEYS.
- **Barra lateral izquierda** (60–80 px según densidad):
  - herramientas FX / MIX, ZONES y LIBRARY;
  - SETTINGS separado abajo, como sección de sistema.
- **Barra de estado inferior:** MOTOR, ENLACE (LIVE / HTTP), MIDI, VOICES, DSP (con barra), XRUN, PEDAL, y los conmutadores MAP y TECLADO.
  - Con el monitor oculto (SETTINGS → SISTEMA) solo aparecen las alertas críticas: motor desconectado, audio reintentando, XRUN y sobrecarga DSP.
- Las rutas, los destinos y el estado de MAP / teclado son los mismos (mismas claves de `localStorage`).

### Volumen en escala 0–100 (`params/spec.ts`)
- Afecta a `volume`, `pianoVolume`, `synthMasterVol`, `organVolume`, `pianoLayerVol0–4` y `L1–4_vol`.
- La lectura es la posición real en el rango, `toNorm × 100`, con la misma curva lineal del control.
- La entrada escrita usa la inversa `fromNorm(n / 100)`. Ejemplo: escribir 50 en MASTER deja el motor en 0,75 (rango 0–1,5).
- El redondeo a enteros solo afecta a la lectura. Un valor escrito con decimales conserva su precisión.
- No cambian rangos, pasos, sensibilidad, mapeos ni valores guardados.
- Los dB (GAIN, EQ, umbrales), los niveles de oscilador y envíos, y los medidores conservan sus unidades.
- Nota de lectura: la ganancia unidad (1,0) se ve como **67**, porque el rango real llega a 1,5.

### PERFORM
- **Volumen en la cabecera de cada módulo** (`views/shared/HeadVolume.tsx`): PIANO, SYNTH, ORGAN y MASTER en una fila (etiqueta · knob · 0–100). Es el mismo `ParamKnob`, con el mismo comportamiento y mapeo.
- **MASTER:**
  - las tres tiras de módulo muestran la tecla ON y el **medidor real** del módulo (`modulePeaks`, dBFS); antes repetían el knob LEVEL;
  - el bloque OUTPUT agrupa PAN y TUNE.
- **8 programas en 2 × 4** con **número y nombre dentro de la tecla**:
  - el programa activo se ilumina (LED, borde y nombre en blanco);
  - en modo STORE, los nombres pasan a ámbar.
- QUICK EDIT del piano en una rejilla: cinco knobs en fila y MONO / LEGATO al lado, o junto al título si la columna es estrecha.
- Sin scroll global de 960 × 600 a 3440 × 1440, con y sin teclado virtual.

### Otras páginas
- **ORGAN:** el volumen pasa a la cabecera del panel ORGAN (`HeadVolume`).
- **SYNTH:** la etiqueta del volumen pasa a ser VOL.
- **SETTINGS:**
  - las categorías van en una columna, cada una con su nombre y su descripción;
  - el contenido ocupa una única hoja con título;
  - PANTALLA muestra la densidad activa.

### Densidades adaptativas (`store/density.ts`)
- La densidad se calcula sola con el tamaño del lienzo, tras el zoom / AUTO existentes, y se aplica con `<html data-density>`:

  | Densidad | Cuándo |
  |---|---|
  | COMPACT | menos de 1180 de ancho o menos de 700 de alto |
  | STANDARD | resto de tamaños |
  | EXPANDED | desde 1800 × 1000 |

- Cambian la altura de cabecera, el ancho de la barra lateral, la barra de estado y los tamaños tipográficos de la navegación. Los controles conservan su comportamiento.

### CSS
- Eliminadas las reglas muertas de la cabecera anterior: `.nav*`, `.status*` y sus 20 ajustes responsivos.
- Eliminadas las reglas muertas de la etiqueta "PROGRAM" y del óvalo de los pads.
- Nuevas secciones documentadas: `pro-console.css` §10 (shell, cabecera de volumen, densidades), `perform-polish.css` v41 y `views.css` v41 (SETTINGS).

### Herramientas
- `webui/scripts/layout-audit.mjs` se adapta a la nueva navegación:
  - comprueba `.instnav__link` y `.rail__link`;
  - espera a `.statusbar`;
  - aplaza (nunca restaura ni descarta) una recuperación de sesión pendiente.

### Pendiente de esta etapa (no hecho todavía)
- **PIANO:** reorganizar el Sample Editor en pestañas y grupos contextuales.
- **SYNTH:** superficie contextual por motor, con integración visual de los editores DX7 / MT-32 / D-50.
- **FX / MIX:** inspector contextual y diseños por efecto.
- **ZONES:** teclado y rangos rediseñados.
- **LIBRARY:** inspector.
- **Diálogos:** unificación completa.
- **Navegación de sección:** la barra EDITOR / KEYZONES / FX RACK / LIBRERÍA de cada módulo sigue como columna; queda por decidir si pasa a pestañas.
- **CSS:** consolidación completa de las 11 hojas (hoy siguen en capas: `views` → `pro-console` → `perform-polish` → `stage-buttons` → `hardware-finish`).

---

## Refactor 1.2.1 — bloque 1: seguridad en directo

Este bloque cubre los puntos 3 (PANIC), 4 (recuperación de sesión) y 5 (teclado virtual) del addendum del refactor. Los resultados de las pruebas están en [VALIDATION_REPORT.md](VALIDATION_REPORT.md).

### Cambios por tipo

#### Solo visuales
- El botón PANIC muestra su estado: `data-phase` = idle / sent / accepted / processed / unconfirmed / failed.
- Cada diálogo dibuja su propio PANIC exactamente sobre el de la cabecera (`ui/Modal.tsx`, `ModalPanic`).
  - Motivo: `.console` usa `isolation: isolate`, así que el fondo de un diálogo tapaba la cabecera.
- Aviso **RECUPERAR** en la cabecera mientras hay una recuperación pendiente aplazada.

#### Lógica del frontend
- **PANIC (`store/panic.ts`):** ruta de emergencia fuera de `runAction`, sin cola de acciones ni transacciones.
  - Envío: primero por WebSocket con ack; si falla, por REST con timeout de 2,5 s.
  - Distingue *enviado*, *aceptado* (ack / HTTP 200) y *procesado* (telemetría del hilo de audio). Si no hay confirmación, lo notifica como error: no lo oculta.
- **Recuperación (`layout/LiveAlerts.tsx`):**
  - × / Esc / MÁS TARDE conservan el archivo; antes, cerrar el diálogo ejecutaba `/api/session/discard`.
  - DESCARTAR pide confirmación.
  - El diálogo solo se cierra cuando el motor confirma.
  - Se muestra el aviso que devuelve el motor si restaurar no pudo archivar el archivo.
- **Teclado virtual (`ui/Keyboard.tsx`, `ui/keyHolds.ts`):**
  - seguimiento por pointerId (multitouch);
  - suelta todo al desmontarse u ocultarse, con `blur`, con `visibilitychange` y con `pointerup` / `pointercancel` globales.
- **Notas del teclado en `store/engine.ts`:**
  - por REST se envían en serie: un *note off* no adelanta a su *note on*;
  - un *note off* fallido, o enviado por un socket que se cerró en los 1,5 s siguientes, se reenvía al reconectar, salvo que la tecla vuelva a estar pulsada;
  - solo se reenvían teclas del propio teclado virtual.

#### Cambios mínimos en C++
- **`StageApp::panic(origin)`:** una sola implementación para `/api/panic`, el parámetro mapeable `panic` (MIDI / OSC) y la nueva operación WebSocket `{"op":"panic"}`.
  - El parámetro mapeable ahora también centra la rueda de modulación; antes solo lo hacía la ruta HTTP.
  - No toma `dataMutex`.
- **Telemetría:** `StagePianoEngine::getAllNotesOffProcessed()`, un contador atómico que se incrementa en `forceAllNotesOff` (hilo de audio). Se publica en el estado en vivo como `panic: {requested, processed}`.
  - Los fundidos de 18 / 12 / 7 ms y la bandera de emergencia con la cola MIDI llena no cambian.
- **Sesión (`StageApp.cpp`, `routes/ProgramRoutes.cpp`):**
  - una recuperación pendiente se ofrece en cada arranque, no solo tras un cierre inesperado;
  - una recuperación pendiente anterior se archiva en `session/recovery-archive/recovery-<fecha>.json` en lugar de sobrescribirse;
  - se comprueban los errores de renombrado, copia y borrado;
  - si el autoguardado no se puede apartar, se desactiva en esa sesión para no sobrescribir la única copia;
  - restaurar archiva en lugar de borrar; descartar devuelve 500 si no puede borrar.
  - El plug-in no cambia: sigue sin lock ni autoguardado, porque su sesión es el proyecto del DAW.

### Limitaciones conocidas
- Un *note off* del teclado virtual para una tecla que un controlador externo también mantiene puede liberar esa voz. Los *note on* y *note off* se registran por origen (`heldRouteMask`), pero las voces no guardan su origen. Corregirlo requiere cambiar la asignación de voces del motor, y queda fuera de este bloque.
- Con un diálogo abierto, PANIC también se puede disparar por mapeo MIDI / OSC, que no depende de la interfaz.

### Pendiente del addendum
- §2 inventario del contrato frontend / backend (FRONTEND_BACKEND_CONTRACT.md).
- §6 MIDI Routing.
- §7 densidades Compact / Standard / Expanded.
- §8 plug-in (incluidas varias instancias).
- §9 DEMO.
- §10 carreras del store.
- §11 rediseño visual.
- §13 `npm ci` y scripts de distribución.
- §15 ampliación de layout-audit.
- Los documentos UI_AUDIT.md, DESIGN_SYSTEM.md, FRONTEND_BACKEND_CONTRACT.md y PLUGIN_COMPATIBILITY.md.
