# Sonus Live Stage · Guía de uso · versión 1.2.1

Sonus Live Stage es un instrumento de escenario con tres módulos que suenan a la vez:
**PIANO** (hasta 5 capas de muestras), **SYNTH** (4 capas: analógico, wavetable, FM, DX7, MT-32 y LA32)
y **ORGAN** (drawbars, percusión y rotary). Funciona como aplicación de Windows y como plug-in VST3 dentro de tu DAW.

> Para compilar la aplicación consulta [COMPILAR.md](COMPILAR.md). Licencia y componentes de terceros: [NOTICE.md](../NOTICE.md).
> La versión instalada aparece al pulsar el **logo** de la cabecera (ventana **ACERCA DE**).

---

## Novedades de la versión 1.2.1

| Área | Qué cambia para ti |
|---|---|
| **Sonidos de piano** | Un sonido ya **no pertenece a una capa**: lo cargas en la capa que quieras. Cada archivo de muestras aparece **una sola vez** en el buscador. Los cambios que hagas dentro de una performance o un Program quedan como **variación** y no crean sonidos duplicados (sección 5). |
| **SF2 y SFZ** | Si el archivo trae su propia envolvente o filtro (por ejemplo, un pad con ataque lento), Live Stage la respeta al cargarlo. Los SF2 cargan más rápido y ya no ocupan espacio extra en disco, y ahora se admiten bancos de hasta 1 GB (sección 12). |
| **Shimmer** | Motor nuevo, **Atmosphere v5**: cola limpia y estable, sin armónicos ásperos, y DECAY expresado en segundos. **Los shimmer guardados con versiones anteriores se quitan de tus Programs**: vuelve a configurarlos (sección 9). Además, ahora es mucho más ambiental: WET más amplio, BLOOM que crece de verdad, MOD DEPTH audible y modos STEREO claramente distintos. Tus shimmer v5 se conservan y suenan con estas mejoras. |
| **Efectos** | El **STEREO DELAY** tiene selector **TIEMPO** (LIBRE en ms, BPM PROPIO o BPM MASTER) y solo muestra las perillas que funcionan. El **ANALOG DRIVE** tiene selector **CARÁCTER**. Los efectos de **BUS** del synth y del órgano vuelven a sonar (sección 9). |
| **PERFORM** | TRANSPOSE y OCTAVE SHIFT son ahora pulsadores **− / +** con pantalla, y KB TOUCH es un selector con tres LEDs. Las perillas y los botones tienen un acabado de aluminio cepillado. |
| **Buscador del synth** | Cada resultado indica si reemplaza **todo el synth** (PATCH A–D) o **solo una capa** (→ CAPA), y hay un filtro **QUÉ REEMPLAZA** (sección 4). |
| **Biblioteca** | Cada campo que pide una carpeta o un archivo tiene su propio botón **EXPLORAR…** (sección 2). |
| **Pantalla** | Todos los textos, botones y pantallas siguen el tamaño de la interfaz (sección 2). Tipografías nuevas incluidas en la app (se ven igual en cualquier equipo) y pantallas de valor rediseñadas. |
| **Synth** | Editor reorganizado: FUENTE → OSCILADOR → SALIDA → FILTRO → AMPLIFICADOR, y solo se muestran los controles que hacen algo con el motor elegido. Osciladores con mucho menos aliasing en notas agudas (sección 6). |
| **Carga de samples** | La app y el VST3 comparten la caché sin invalidarse entre sí: ya no se vuelven a decodificar los pianos al cambiar de uno a otro. |
| **Editar parámetros** | Las perillas y faders avanzan en unidades enteras (TUNE de 1 en 1 ct, volumen de 1 en 1 %). **Clic en el valor** para escribirlo con decimales; **Shift** para ajuste fino (sección 2). |

---

## 1. Instalación

**Aplicación (Windows 10 / 11)**
1. Descomprime `SonusLiveStage-1.2.1-win64.zip` en una carpeta, por ejemplo `C:\Live Stage`.
2. Ejecuta `SonusLiveStage.exe`. Se abre la ventana de la consola.

Tus datos (Programs, sonidos, presets, mapeos, enrutado, logs y autoguardado) se guardan en
`%LOCALAPPDATA%\Live Stage`, nunca junto al ejecutable. Puedes actualizar la app sin perderlos.

> **Al actualizar a 1.2.1:** la primera vez que abras la app, Live Stage actualiza tus datos.
> Antes de tocar cada archivo guarda una copia con la extensión `.before-v35.bak` o `.before-shimmer-v5.bak` en la misma carpeta.

**Plug-in VST3**
1. Copia la carpeta `Sonus Live Stage.vst3` a `C:\Program Files\Common Files\VST3`.
2. Vuelve a escanear los plug-ins en tu DAW (Reaper, Cubase, Ableton Live, Studio One…).
3. Insértalo como **instrumento** en una pista MIDI.

El plug-in usa los mismos datos que la app: los Programs, sonidos, presets y la biblioteca de muestras se comparten.

**Requisitos:** Microsoft Edge WebView2 Runtime, que ya viene con Windows 10 / 11. Las muestras de
instrumentos y las ROMs no se incluyen: tú aportas las tuyas (ver la sección 12).

---

## 2. Primeros pasos

1. **Audio:** en **SETTINGS → AUDIO · MIDI**, panel **AUDIO ENGINE**, elige tu interfaz.
   - Usa **ASIO** si tu interfaz lo tiene, o **WASAPI** si no.
   - Elige la frecuencia de muestreo y el buffer (128 o 256 muestras es un buen punto de partida en directo) y pulsa **APLICAR**. **TONO DE PRUEBA** comprueba que suena.
2. **Teclado MIDI:** en el mismo **SETTINGS → AUDIO · MIDI**, panel **MIDI INPUTS**, activa tu teclado.
   - El indicador **MIDI** de la cabecera se pone verde.
   - Si lo desconectas y lo vuelves a conectar, Live Stage lo reabre solo.
3. **Muestras:** en **LIBRARY → SAMPLE SOURCES**:
   1. elige **CARPETA** (o **ARCHIVO** para un solo instrumento);
   2. pulsa **EXPLORAR…** y selecciona la carpeta, o escribe la ruta (por ejemplo `D:\Samples`);
   3. pulsa **AÑADIR**.

   Las muestras originales nunca se copian ni se modifican. La primera carga de algunos formatos se convierte a una caché PCM y puede tardar; a partir de ahí, las cargas son rápidas. **PREPARAR BIBLIOTECA** lo hace por adelantado para toda la biblioteca.
4. **Prueba:** pulsa **KEYS** en la cabecera para mostrar el teclado en pantalla, o toca tu teclado.

**Tamaño de la interfaz:** en **SETTINGS → PANTALLA**.
- **AUTO** adapta la consola a la ventana en cualquier resolución.
- **TAMAÑO** (75 % … 150 %) amplía o reduce toda la interfaz: textos, botones, perillas y pantallas. Atajos: **Ctrl +**, **Ctrl −** y **Ctrl 0** para restablecer (**⌘** en Mac).
- El selector de tema (**STAGE** / **STUDIO DARK**) cambia el color del chasis.
- Es una preferencia de este equipo: no cambia ningún sonido ni Program.

**Ajustar perillas y faders**

Cada perilla y fader muestra su valor en una pequeña pantalla. Hay dos formas de cambiarlo:

| Cómo | Qué hace |
|---|---|
| **Arrastrar** (arriba / abajo) | Avanza en unidades enteras de lo que se ve: 1 ct, 1 dB, 1 %, 1 ms, 1 Hz, 1 BPM… Así el TUNE o el volumen caen en valores limpios |
| **Rueda del ratón** | Igual, a pasos cortos |
| **Flechas ↑ ↓ / → ←** | ±1 unidad exacta (por ejemplo, TUNE +1 ct) |
| **RePág / AvPág** | ±10 unidades |
| **Mantener Shift** | Ajuste fino con cualquiera de los anteriores: el último decimal que muestra la pantalla (0,1 ct, 0,1 dB, 0,1 %…) |
| **Doble clic en la perilla** | Valor por defecto |
| **Clic en la pantalla del valor** (o **Intro / F2** con la perilla seleccionada) | Escribe el valor exacto, con los decimales que quieras |

**Escribir un valor:**
- Al hacer clic, el valor actual queda seleccionado: escribe el nuevo y pulsa **Intro**. **Esc** cancela.
- Un número sin unidad usa la unidad que se está mostrando: si ves «120 ms» y escribes 300, son 300 ms.
- También puedes escribir la unidad: `250 ms`, `1.5 s`, `2k` (2 kHz), `440 Hz`, `-3 dB`, `L30` / `R20` / `C` (panorama), `ON` / `OFF`. Vale la coma o el punto decimal.
- Si el texto no se entiende, el recuadro se marca en ámbar y sigue abierto para corregirlo.
- Los valores fuera de rango se ajustan al mínimo o máximo del parámetro.

**Cabecera (siempre visible)**

| Control | Qué hace |
|---|---|
| PERFORM · PIANO · SYNTH · ORGAN · FX/MIX · ZONES · LIBRARY · SETTINGS | Páginas |
| MIDI · DSP · LIVE | Teclados conectados, carga de CPU del audio y estado del motor |
| BPM · EXT · TAP | Tempo maestro: escribe el valor, sigue el **MIDI CLOCK** externo (**EXT**) o marca el pulso (**TAP**) |
| **PANIC** | Corta todas las notas, suelta el pedal y centra el pitch bend |
| **MAP** | Modo de mapeo: resalta los controles que se pueden asignar a MIDI / OSC |
| **KEYS** | Muestra u oculta el teclado de 88 teclas en pantalla |
| **Logo** | Abre **ACERCA DE**: versión, licencia, créditos, tu carpeta de datos y el botón **APOYAR** (se abre en tu navegador) |

---

## 3. PERFORM: la página para tocar

PERFORM reúne todo lo necesario en directo. Para la edición profunda, cada módulo tiene un **EDIT ↗** que abre su página.

**PIANO (izquierda)**
- **Instrumentos:** el selector de categoría con **◀ ▶** recorre los instrumentos, y **BROWSER** abre el buscador (sección 4).
- **Capas L1–L5:**
  - el LED de cada capa la enciende o apaga;
  - pulsa el nombre para cargar otro sonido en esa capa;
  - **×** vacía la capa y la perilla **LEVEL** controla su nivel;
  - debajo del nombre aparecen su rango de teclas y, si existe, su desplazamiento (p. ej. `+1 OCT -3 ST`).
- **KEYZONES** muestra el reparto de teclas y **QUICK EDIT** los ajustes rápidos de la capa seleccionada.

**Centro**
- **Pantalla del Program:**
  - nombre del Program;
  - qué suena en cada módulo, incluido el nombre del preset de synth u órgano (o su origen: USUARIO, D-50…);
  - capas activas y voces sonando.
- **MASTER:**
  - nivel de cada módulo y nivel MASTER;
  - **TRANSPOSE** (±12 semitonos) y **OCTAVE SHIFT** (±2 octavas): pulsa **−** o **+**. La pantalla se ilumina en ámbar cuando no están en 0, para que veas de un vistazo que el teclado está desplazado;
  - **KB TOUCH**: pulsa la tecla para pasar por **LIGHT → NORMAL → HEAVY**. El LED encendido indica la respuesta activa (LIGHT suena fuerte con poca fuerza, HEAVY pide tocar más fuerte);
  - **SOFT REL**: apagado de notas más suave.
- **PROGRAM MEMORY · 8 SLOTS:**
  - pulsa un pad para recuperar ese Program;
  - para guardar: **STORE** y después el pad de destino;
  - **INIT** reinicia el sonido actual sin borrar ningún Program.

**SYNTH (derecha arriba):** categoría con **◀ ▶**, **BROWSER**, **★** (favorito) y las capas **A–D**. Las perillas son **LEVEL** y **TIMBRE**.

**ORGAN (derecha abajo):** **BROWSER**, **ROTARY** (la pantalla indica SLOW o FAST), **LEVEL**, **DRIVE** y los 9 drawbars.

> Un **Program** guarda todo: capas de piano con sus muestras y ajustes, synth, órgano, efectos, zonas y sus propios mapeos.
> Si cambias algo y no lo guardas con STORE, el indicador de cambios sin guardar te lo recuerda.

---

## 4. El buscador de sonidos (BROWSER)

El mismo buscador sirve para piano, synth y órgano. Se abre desde **BROWSER** en PERFORM o en la página del módulo.

- **Columna izquierda (filtros):**
  - **ORIGEN:** fábrica, editado, usuario, DX7, D-50, MT-32, sonidos del piano (**DEL ARCHIVO** / **GUARDADO**) y performances;
  - **QUÉ REEMPLAZA** (cuando el módulo mezcla los dos tipos): todo el módulo o solo una capa;
  - **★ FAVORITOS** y **⟲ RECIENTES**;
  - **CATEGORÍAS**, **MOTOR / FORMATO** y **ETIQUETAS**.
- **Búsqueda:**
  - cada palabra debe aparecer, y no importan los acentos ("organo" encuentra "Órgano");
  - `#etiqueta` busca una etiqueta exacta;
  - **ORDEN:** número, nombre, categoría, recientes, más usados u origen;
  - **vistas:** lista, agrupada por categoría o tarjetas.
- **Cargar sin riesgos en directo:**
  - un clic solo selecciona;
  - **doble clic**, **Enter** o el botón **CARGAR** cargan el sonido;
  - **PRE-ESCUCHA** (apagada por defecto) carga mientras te mueves con las flechas.
- **Panel de detalles:**
  - un recuadro explica **qué reemplaza** el sonido elegido antes de cargarlo;
  - elige la capa de destino (**CARGAR EN LA CAPA** L1–L5, o **CAPA DESTINO** A–D en el synth);
  - cambia la categoría y añade etiquetas (también a los presets de fábrica);
  - **★ FAVORITO**;
  - en los presets y sonidos de usuario: **RENOMBRAR**, **DUPLICAR** y **BORRAR**.
- **Teclas:**
  - **↑ ↓** mueven la selección;
  - **/** va a la búsqueda;
  - **F** marca favorito;
  - **Esc** cierra.
- **FUENTES** (solo synth): **DX7 · CARTUCHOS…** importa o borra cartuchos `.syx`, y **MT-32 · ROMS…** muestra el estado de las ROMs.

**Qué reemplaza cada cosa en el synth**

| Etiqueta en el resultado | Qué hace al cargarlo |
|---|---|
| **PATCH A–D** (presets de fábrica, de usuario y patches D-50) | Reemplaza todo el synth: las 4 capas, macros, LFO, modulación y efectos. Un patch **D-50** reparte sus tones en las capas A–D y apaga las que no usa |
| **→ CAPA B** (voces DX7 y MT-32) | Solo cambia la capa elegida. Las otras capas, las macros y los efectos no cambian |

---

## 5. PIANO: sonidos, variaciones y performances

### Los tres conceptos

| | Qué es | Ejemplo |
|---|---|---|
| **Sonido** | Un archivo de muestras con sus ajustes: envolvente, filtro, EQ, efectos de la capa, rueda, glide, envíos y mapeos de SONIDO. **No pertenece a ninguna capa**: se carga en la que elijas | «Piano 1» |
| **Performance** | Las 5 capas del piano juntas. Cada capa usa un sonido (o una variación) y tiene su zona, nivel y transposición | «Piano + Pad» |
| **Variación** | Un sonido que has modificado **dentro** de una performance o un Program. Se guarda con esa performance o Program; el sonido original no cambia | «Piano 1» con un ataque más lento solo en «Piano + Pad» |

**Cada archivo de muestras ya es un sonido.** En el buscador aparece una sola vez:
- **DEL ARCHIVO**: con sus ajustes iniciales. En SF2 y SFZ, con la envolvente y el filtro que traiga el propio archivo.
- **GUARDADO**: con los ajustes que guardaste para él. El nombre del resultado es el nombre de tu sonido, y el archivo aparece como detalle.

Solo verás otra entrada del mismo archivo si guardaste explícitamente un sonido **nuevo** a partir de él (marcado como **Variante**).

### Páginas y controles

- **LAYER MIX:** nivel, encendido y selección de las 5 capas.
- **SAMPLE EDITOR** (el sonido de la capa seleccionada):
  - la cabecera indica **SONIDO: nombre** o **AJUSTES DEL ARCHIVO**;
  - **● VARIACIÓN** aparece cuando la capa ya no coincide con su sonido guardado;
  - pestaña **EDIT**: envolvente, afinación fina, filtro y ganancia; rueda de modulación (cutoff, volumen, vibrato); EQ propio; modo **MONO / LEGATO / PORTAMENTO**;
  - pestaña **INSERTS**: efectos propios del sonido;
  - pestaña **SOUNDS**: lista de sonidos guardados para cargarlos en esta capa, y guardado rápido de la capa como sonido nuevo.
- **GUARDAR SONIDO** (cabecera del SAMPLE EDITOR):
  - **SOBRESCRIBIR «nombre»** actualiza el sonido. Las performances y Programs que ya lo usan **no cambian**: cada uno conserva su copia;
  - **GUARDAR COMO NUEVO** crea otro sonido a partir del mismo archivo;
  - **Sonido principal de este sample** hace que sea el que aparece en el buscador y el que se carga al abrir el archivo.
- **PIANO PERFORMANCES:** guarda y carga combinaciones de las 5 capas. Una performance recuerda qué capas eran variaciones.

**Flujo recomendado**
1. Carga un archivo en una capa y ajústalo en el SAMPLE EDITOR.
2. Pulsa **GUARDAR SONIDO** para tenerlo disponible en cualquier capa y performance.
3. Combina capas y guarda la **PERFORMANCE** (o el Program completo con STORE).
4. Los retoques para una canción concreta se hacen en la performance: el sonido original queda intacto.

En **LIBRARY → SOUNDS** gestionas todos los sonidos: **◆** marca el sonido principal de cada archivo, **PRINCIPAL** cambia cuál lo es, y el selector **L1–L5** indica en qué capa se carga al pulsarlo.

---

## 6. SYNTH

- **Barra de patch:**
  - **◀ ▶** recorren los 184 presets de fábrica;
  - **BROWSER** abre el buscador y **★** marca favorito;
  - **GUARDAR** crea un **preset nuevo de usuario** o guarda la edición sobre el preset de fábrica (el original se puede restaurar);
  - el nombre del preset de usuario aparece en esta pantalla y en PERFORM, también tras reiniciar o recuperar un Program.
- **Capas A–D:** cada capa tiene su propio motor. El editor sigue el recorrido de la señal, con un color por etapa:

| Tarjeta | Qué contiene |
|---|---|
| **1 · FUENTE** (ámbar) | Botones del **motor**: SUBTRACTIVE, FM 2-OP, WAVETABLE, FM4, LA HYBRID, DX7, MT-32, LA32. Debajo, la **forma de onda** (agrupada en CLÁSICAS, ANALÓGICAS, ENSEMBLE, DIGITALES y ADITIVAS), la **wavetable** o el **algoritmo**, y la pantalla OSC con la forma que suena |
| **OSCILADOR** | Solo los controles que usa la onda o el motor elegido: **MEZCLA** (SAW / PULSE / SUB / NOISE en JUNO, JUPITER y TRIPLE VCO), **OSC 2**, **PULSO** (PW, PWM), **FM**, **WAVETABLE / PARCIALES**. Si la onda no tiene ajustes propios (SAW, SINE…), la tarjeta no aparece |
| **SALIDA** | DRIVE (antes del filtro), LEVEL, PAN y GAIN de la capa |
| **2 · FILTRO** (cian) | Filtro y su envolvente. En **LA32** es la TVF del chip: no hay tipo de filtro |
| **3 · AMPLIFICADOR** (verde) | Envolvente de amplitud y VEL→AMP |

  - **FM4:** los cuatro operadores aparecen en una tabla (RATIO, LEVEL, ATK, DEC, SUS) junto a FEEDBACK y VEL→MOD.
  - **DX7 y MT-32:** el sonido sale de su propia voz (operadores y envolventes del DX7, timbre del MT-32), así que no se muestran el filtro ni las envolventes del synth. El navegador de cartuchos o timbres ocupa ese espacio.
  - Los osciladores trabajan a **doble frecuencia de muestreo** internamente: las notas agudas suenan limpias, sin frecuencias espurias metálicas.
- **Pestañas inferiores:**
  - **LFO** y **MATRIZ** (modulación);
  - **EXPRESIÓN** (rueda, aftertouch, transitorios);
  - **VOICE** (poly / mono / legato, glide);
  - **SEQ** (secuenciador de 16 pasos) e **INSERTS** (efectos de la capa, EQ).

> Las voces **DX7** y **MT-32** del buscador se cargan en **una capa**; los presets y los patches **D-50** reemplazan **las cuatro** (sección 4).

---

## 7. ORGAN

- **Modelo** de órgano y registros rápidos (**FULL, JAZZ, GOSPEL, ROCK, BALLAD, FLUTE**).
- **DRAWBARS**: 9 tiradores (16' … 1'). Haz clic o arrastra sobre cada uno.
- **VIBRATO / CHORUS**, **PERCUSSION**, **ROTARY** (SLOW / FAST) y **ENSEMBLE CHORUS**.
- **USER PRESETS** guarda tus registros, y **BROWSER** los busca junto a los de fábrica.

---

## 8. ZONES: splits, capas y transposición

Cada módulo tiene su rango de teclas, y cada capa (piano L1–L5, synth A–D) el suyo dentro del módulo.
- **LOW / HIGH:**
  - **« − + »** mueven el límite;
  - **LEARN** lo fija con la siguiente tecla que toques (**Esc** cancela).
- **OCT / SEMI:** octava (±2) y semitonos (±12) **de cada capa**, que se suman al TRANSPOSE global.
  - La cápsula se ilumina en ámbar cuando la capa está desplazada, y **0** la devuelve a su sitio.
  - En el synth, OCT / SEMI forman parte del preset.
- Una capa nunca suena fuera de la zona de su módulo: la parte que queda fuera se ve rayada.

**Ejemplo, bajo a la izquierda y piano a la derecha:**
- piano L1 de C3 a C8;
- synth A de C0 a B2 con OCT −1.

---

## 9. FX / MIX

- Racks de efectos (**PIANO, SYNTH, ORGAN, MASTER**) con 5 ranuras cada uno: **CHORUS, PHASER, TREMOLO, FLANGER, STEREO DELAY, REVERB, ANALOG DRIVE, AUTO-PAN, COMPRESSOR, BITCRUSHER, STEREO WIDTH** y **PARAMETRIC EQ**.
- **SENDS**: cuánto envía cada capa o módulo a cada ranura.
- Cada rack tiene un **PARAMETRIC EQ** de 5 bandas: elige si va antes de la ranura 1 (**PRE**), entre dos ranuras o después de la 5 (**POST**).
- El **REVERB** ofrece **ROOM, PLATE, HALL** y **SHIMMER** (selector **ALGORITHM**).
- **ANALOG DRIVE:** el selector **CARÁCTER** elige **SUAVE** (saturación de válvula), **DURO** (recorte) o **FOLD** (pliegue, muy agresivo).

### STEREO DELAY

El selector **TIEMPO** decide de dónde sale el tiempo del eco. Solo aparecen las perillas que intervienen en cada modo:

| TIEMPO | Perillas | Uso |
|---|---|---|
| **LIBRE (ms)** | **TIME**, de 20 ms a 2 s | Ecos libres, slapback |
| **BPM PROPIO** | **BPM** (30–300) + **NOTA** | Tempo fijo guardado con el Program, independiente del tempo maestro |
| **BPM MASTER** | **NOTA** | Sigue el tempo maestro (TAP / MIDI clock) |

- **FEEDBACK:** número de repeticiones.
- **DAMPING:** oscurece todos los ecos, incluido el primero.
- **PING-PONG ON:** el eco arranca a la izquierda y alterna lado en cada repetición.
- **LEVEL:** volumen de los ecos.

Los delays creados con versiones anteriores conservan su forma de calcular el tiempo; el selector muestra los modos que admiten.

### Efectos de bus (SYNTH BUS y ORGAN BUS)

En **FX / MIX → MODULE FX**, o en la pestaña **FX RACK** del synth y del órgano (**SYNTH BUS FX / ORGAN BUS FX**), cada módulo tiene su propia cadena: modulación (chorus, phaser, tremolo, flanger), delay, reverb y drive / auto-pan.
- Los **SENDS** de cada capa (A–D en el synth) deciden cuánto llega a cada bus.
- Al apagar un efecto de bus, su cola termina de sonar sin cortes.
- Los efectos globales para todo el sonido están en **MASTER RACK**.

### Shimmer Atmosphere v5

El shimmer es una reverb larga que añade una copia transpuesta (normalmente una octava arriba) que vuelve a entrar en la cola y crea un halo brillante y ambiental.

**Cómo empezar:** en una ranura vacía elige **REVERB** y en **ALGORITHM** elige **SHIMMER**. Arranca con un ajuste ambiental listo para tocar:
- cola de unos 11 s;
- voz A a +12 st con una voz B discreta a +7 st;
- grano de 184 ms;
- modulación lenta (±0,6 ms) y **WET** al 60 %, con la atmósfera casi al nivel de la señal directa.

Después envía señal a esa ranura desde **SENDS**.

| Control | Qué hace |
|---|---|
| **WET** | Nivel del efecto. Al 100 % la atmósfera suena por encima de la señal directa; al 50–60 %, a un nivel parecido |
| **DECAY** | Duración de la cola, en **segundos** (1,2 s … 40 s). Para pads ambientales, 8–20 s |
| **SPACE** | Tamaño del espacio |
| **PRE-DELAY** | Retardo antes de que empiece la reverb |
| **DARKNESS** | Cuánto se apagan los agudos a lo largo de la cola |
| **LOW CUT / HIGH CUT** | Filtros de la señal húmeda |
| **DIFFUSION** | Densidad: más alto suena más liso, más bajo deja oír ecos |
| **MOD RATE / MOD DEPTH** | Movimiento interno de la cola (MOD DEPTH en ms, hasta ±3 ms). Poco: limpio y afinado; ±0,5–1 ms: exuberante tipo coro; más: ondulante |
| **PITCH** | **BYPASS** (sin voces transpuestas, reverb pura), **SINGLE** (voz A), **DUAL** (voces A y B), **SINGLE REV / DUAL REV** (voces invertidas) |
| **PITCH A / PITCH B** | Intervalo de cada voz, en semitonos (±24) |
| **A LEVEL / B LEVEL** | Nivel de cada voz. A 0 la voz se apaga del todo |
| **PITCH RETURN** | Cuánto vuelve a entrar la voz transpuesta en la cola: es la «cantidad de shimmer» |
| **GRAIN** | Tamaño del grano del transpositor. Más largo es más suave; más corto, más definido |
| **TONE** | Brillo de las voces transpuestas |
| **WIDTH** | Anchura estéreo de toda la atmósfera: 0 % mono, 100 % la imagen natural del modo STEREO, 150 % más abierta |
| **BLOOM** | Cómo crece la cola: alto = la reverb «florece» poco a poco (≈ 0,8 s hasta su máximo), bajo = respuesta inmediata. No cambia el volumen |
| **STEREO** | **MONO** (mono, para sistemas de un canal), **SMALL ST** (espacio pequeño y estrecho), **MEDIUM ST** (intermedio), **BIG ST** (el más grande y abierto, sigue siendo compatible en mono) |
| **COLOR** | **BRIGHT** (aire y brillo) o **DARK** (cola cálida y oscura) |
| **FREEZE** | Congela la cola y la mantiene indefinidamente; al soltarlo, decae |

**Consejos para un shimmer ambiental limpio**
- Las octavas (+12, +24) son las que más se realimentan; la quinta (+7) suena en la salida pero se realimenta poco, para que no se acumulen notas extrañas.
- Si oyes demasiado brillo acumulado, baja **PITCH RETURN** o **TONE** antes que el WET.
- Para un piano con halo discreto: PITCH **SINGLE**, PITCH A **+12**, PITCH RETURN 30–40 %, DECAY 6–10 s.
- Para una reverb larga **sin** transposición usa PITCH **BYPASS**.
- Para un pad «nube»: BLOOM 80–100 %, MOD DEPTH ±0,6–1 ms, DECAY 15–25 s, STEREO **BIG ST**, COLOR **DARK**.

> **Al actualizar a 1.2.1:** los shimmer guardados con versiones anteriores no se pueden trasladar al motor nuevo. Live Stage los quita de tus Programs, performances y presets la primera vez que abres la app; la ranura queda vacía para que la configures de nuevo. Las demás reverbs y efectos no cambian.

---

## 10. Varios teclados y canales: ENRUTADO MIDI

En **SETTINGS → ENRUTADO MIDI** (panel **MIDI ROUTING**) decides qué toca cada teclado o canal, como en Reaper.

1. Activa el enrutado (**DESACTIVADO** → **ACTIVADO**). Desactivado, todo el MIDI toca todo, como siempre.
2. Elige una plantilla:
   - **TODO A TODO**;
   - **CANAL 1·2·3 → PIANO·SYNTH·ORGAN**;
   - **TECLADO 1 → PIANO · TECLADO 2 → SYNTH** (aparece si tienes dos o más teclados activos).
3. O crea reglas a mano con **+ REGLA**: **ENTRADA** (un teclado o *cualquiera*), **CANAL** (OMNI o 1–16) y **DESTINOS**:
   - **PIANO** con sus capas L1–L5;
   - **SYNTH** con A–D;
   - **ORGAN**.

Detalles para tocar en directo:
- Las notas que ya suenan terminan con el enrutado con el que empezaron: cambiar reglas nunca deja notas colgadas.
- La misma tecla en dos teclados no se corta entre sí.
- **PEDAL POR TECLADO** (activado por defecto): el sustain de cada teclado sostiene solo sus capas. Apágalo si quieres que un pedal sostenga todo.
- El teclado en pantalla (KEYS) siempre toca todo.
- La rueda de modulación, el pitch bend y el aftertouch siguen siendo globales: afectan a todos los módulos.
- Si una entrada no tiene ninguna regla, el panel avisa «Sin regla (no suenan)».

---

## 11. Mapear controles MIDI y OSC

1. Pulsa **MAP** en la cabecera: los controles mapeables se resaltan.
2. Haz **clic derecho** sobre una perilla, botón o fader y pulsa **APRENDER**.
3. Mueve el control de tu teclado o envía el mensaje OSC.

Opciones de cada mapeo:
- **Canal:** OMNI o 1–16. Un mapeo con canal solo responde a ese canal.
- **Teclado:** «cualquier teclado» o uno concreto. Es útil si dos teclados envían el mismo CC.
- **Ámbito**, del que más manda al que menos:
  - **PROGRAMA** (va con el Program);
  - **PERFORMANCE** en el piano o **PRESET** en synth y órgano (va con la performance o el preset del módulo);
  - **SONIDO L1–L5** (va con el sonido de una capa de piano y lo acompaña a cualquier capa en la que lo cargues);
  - **SISTEMA** (siempre activo, en cualquier Program).
- **Toma de control:**
  - **PICKUP**: el parámetro no salta hasta que el control alcanza su valor;
  - **JUMP**: salta en cuanto mueves el control;
  - **RELATIVE**: para encoders.
- **Rango:** mínimo, máximo e invertir.
- **Botones:** continuo, **TOGGLE** o **MOMENTARY**.

Algunos parámetros se pueden mapear también a pads o pedales: **PROGRAM 1–8** (cambiar de Program) y **PANIC**.

**Lista de mapeos:** **SETTINGS → MAPEOS · OSC** muestra todos los mapeos, filtrables por ámbito, y permite borrarlos o mapear parámetros que no tienen control en pantalla.

**OSC (tablet, TouchOSC, REAPER…):** en **SETTINGS → MAPEOS · OSC**.
- Copia en tu controlador la IP y el puerto de **ESTE EQUIPO** (puerto 9000).
- Escribe la IP y el puerto del **DISPOSITIVO**.
- **FEEDBACK** devuelve los valores al controlador.
- **SOLO ESTA IP** ignora a cualquier otro equipo de la red.

---

## 12. Muestras, ROMs y cartuchos

| Qué | Formatos / dónde |
|---|---|
| Muestras de piano / instrumentos | `.npno`, `.nsmp`, `.nsmp3`, `.nsmp4`, `.ns2p`, `.ns3f`, `.nsp`, `.sf2`, `.sfz`, `.wav`. Se añaden en **LIBRARY → SAMPLE SOURCES** |
| ROMs del Roland MT-32 | Copia tus volcados (p. ej. `MT32_CONTROL.ROM` y `MT32_PCM.ROM`) en `%LOCALAPPDATA%\Live Stage\roms\mt32` y reinicia |
| Cartuchos DX7 (`.syx`) | BROWSER del synth → **FUENTES → DX7 · CARTUCHOS… → importar** |
| Bancos de patches D-50 (sysex) | Cópialos en `%LOCALAPPDATA%\Live Stage\roms` (también valen subcarpetas) |

**SF2 y SFZ**
- Los bancos SF2 con varios presets piden en el buscador cuál cargar (**ELEGIR PRESET…**).
- **Envolvente y filtro del archivo:** si un SF2 o SFZ define su propio ataque, decay, sustain, release o filtro paso bajo, Live Stage los aplica al cargarlo. El mensaje de carga lo indica con «· envolvente del archivo». Lo que el archivo no define conserva los valores de Live Stage. Si después guardas un sonido para ese archivo, se usan tus ajustes.
- Los **SF2** se leen directamente del archivo, sin caché: cargan en milisegundos y no ocupan espacio extra en disco. Se admiten bancos de hasta 1 GB de audio.
- Los **SFZ** usan WAV de 16 bits, 24 bits o float. Se cargan en paralelo y quedan en la caché PCM para la siguiente vez.

Sin ROMs del MT-32, usa los presets **LA32** del synth, que generan un parcial LA32 por síntesis.

**Si mueves o renombras la carpeta de muestras** (o cambias de disco): **LIBRARY → SAMPLE SOURCES → Reubicar una carpeta movida o renombrada**.
1. **Carpeta anterior:** la ruta donde estaban. Usa **EXPLORAR…** o, si ya no existe, escríbela.
2. **Carpeta actual:** donde están ahora (**EXPLORAR…**).
3. Pulsa **REPARAR REFERENCIAS**. Los Programs, performances y sonidos vuelven a encontrar sus muestras.

Un sonido guardado reconoce su archivo aunque esté en otra carpeta (mismo nombre y tamaño), así que una biblioteca copiada a otro disco sigue funcionando.

Tras reparar las referencias, la caché que quedó duplicada en la ruta antigua se libera sola.

**Caché PCM16.** Debajo de la barra de progreso se ve cuánto ocupa la caché, cuánto está **en uso**, cuánto está **sin uso** y el espacio libre del disco. «Sin uso» es la caché de samples borrados o movidos, los duplicados y los restos de una preparación interrumpida.
- **PREPARAR BIBLIOTECA** borra primero la caché sin uso y después prepara la biblioteca y los samples que usan tus Programs, sonidos y performances, aunque estén fuera de la biblioteca.
- **LIBERAR SIN USO** borra solo la caché sin uso, sin preparar nada.
- **BORRAR Y REGENERAR…** vacía toda la caché y la vuelve a crear (pide confirmación). Úsalo si sospechas de una caché dañada. Hasta que termine, la primera carga de cada instrumento es más lenta.

Solo se borran archivos de caché de Live Stage. Los samples originales y cualquier otro archivo de esa carpeta no se tocan. La carpeta de la caché se cambia en el campo **Caché PCM16**, con su propio **EXPLORAR…**.

---

## 13. Seguridad en directo

En **SETTINGS → SISTEMA**, panel **SEGURIDAD EN DIRECTO**:
- **Programs con muestras que faltan:** Live Stage avisa al arrancar, para que no lo descubras en el escenario.
- **Recuperación tras un cierre inesperado:** si la app se cerró sin querer, al reabrirla ofrece recuperar el último estado. El autoguardado se hace cada 30 s.
- **Dispositivo de audio caído:** si se detiene, el motor lo reabre solo (*watchdog*).
- **RAM DE SAMPLES:** límite de memoria para muestras. Se liberan las que no se usan, nunca las de los 8 Programs ni las de las capas activas.
- **AUDIO:** carga del DSP, XRUN y bloques lentos. **RESET XRUN** pone los contadores a cero.
- **MIDI CLOCK · EXT CLOCK:** el tempo maestro sigue a un reloj externo.
- **PROGRAM CHANGE:** **OMNI**, un **CANAL** concreto o **IGNORAR**. Úsalo para que unos pads o una pedalera no cambien el Program por error.
- **ALL NOTES OFF · CC 120 / 123:** apágalo si algún controlador envía «all notes off» al conectarse. **PANIC** funciona siempre.

---

## 14. Acceso desde otros dispositivos

Por seguridad, solo la ventana de Live Stage puede controlar el motor. En **SETTINGS → SISTEMA → RED · ACCESO** (fila **ACCESO WEB**):
- **NAVEGADOR** permite abrir la consola en un navegador de este equipo, en `http://localhost:8080`.
- **RED LOCAL** permite controlarla desde una tablet u otro equipo de la red. Requiere NAVEGADOR y reiniciar la app.

Actívalos solo en redes de confianza. El botón **EXPLORAR…** de la biblioteca solo está disponible en la ventana de la app; desde un navegador escribe la ruta.

---

## 15. Live Stage como plug-in (VST3)

- El editor muestra **la misma consola**. Cada instancia tiene su propio motor.
- El **proyecto del DAW** guarda el sonido completo de la instancia: capas con sus muestras, synth, órgano, efectos, mapeos y nombres de preset.
- Los **8 Programs** aparecen como programas del DAW.
- **Automatización:** 27 parámetros, entre ellos:
  - niveles de módulos y de capas;
  - TIMBRE y macros del synth;
  - drawbars, DRIVE y ROTARY del órgano;
  - mezcla de reverb y delay.

  Al mover una perilla en la consola, el DAW puede grabarla.
- **Multitímbrico:** con **ENRUTADO MIDI** por canal, una sola pista puede tocar piano por el canal 1 y synth por el canal 2.
- El audio, la frecuencia de muestreo y las entradas MIDI los gestiona el DAW. SETTINGS lo indica.
- El plug-in no usa OSC.
- Las ROMs del MT-32 deben estar en `%LOCALAPPDATA%\Live Stage\roms\mt32`.

---

## 16. Opciones de arranque (avanzado)

`SonusLiveStage.exe [carpeta de muestras] [opciones]`

| Opción | Efecto |
|---|---|
| `D:\Samples` | Carpeta de muestras inicial |
| `--browser` | Abre la consola en el navegador en lugar de la ventana |
| `--web` | Permite el navegador solo en esta sesión |
| `--lan` | Escucha en la red local solo en esta sesión |
| `--console` | Muestra una consola con el log en vivo |
| `--headless` | Solo el motor y el servidor, sin ventana (pruebas) |

---

## 17. Solución de problemas

| Problema | Qué hacer |
|---|---|
| «No se pudo abrir el puerto 8080» | Live Stage ya está abierto: ciérralo o usa la ventana existente |
| No suena nada | SETTINGS → AUDIO · MIDI: comprueba el dispositivo y prueba **TONO DE PRUEBA**. Mira que el módulo esté encendido (LED) y que el MASTER no esté a cero. Prueba PANIC |
| El teclado no responde | SETTINGS → AUDIO · MIDI → MIDI INPUTS: actívalo. Si usas ENRUTADO MIDI, revisa que tenga una regla |
| Todo suena más agudo o más grave | Mira las pantallas de **TRANSPOSE** y **OCTAVE SHIFT** en PERFORM: si están en ámbar, no están en 0 |
| Una capa no suena en una zona del teclado | ZONES: revisa LOW / HIGH de la capa y de su módulo |
| «Faltan muestras» en un Program | LIBRARY → SAMPLE SOURCES: añade la carpeta o usa **Reubicar** (sección 12) |
| Un sonido de piano aparece dos veces en el buscador | Solo ocurre si guardaste un sonido **nuevo** a partir del mismo archivo (marcado «Variante»). Bórralo o hazlo principal en LIBRARY → SOUNDS |
| La capa muestra **● VARIACIÓN** | La capa difiere de su sonido guardado. Es normal si la retocaste para esta performance. Para que el cambio pase al sonido, usa GUARDAR SONIDO → SOBRESCRIBIR |
| Desapareció un shimmer de mi Program | Era de una versión anterior: vuelve a crearlo (sección 9). Hay copia del archivo original con la extensión `.before-shimmer-v5.bak` |
| El shimmer suena áspero o con notas raras | Baja **PITCH RETURN**, usa intervalos de octava (+12 / +24), sube **GRAIN** o baja **MOD DEPTH** |
| Chasquidos o cortes | Sube el buffer en SETTINGS → AUDIO · MIDI y revisa DSP / XRUN en SETTINGS → SISTEMA |
| Textos demasiado pequeños o grandes | SETTINGS → PANTALLA → TAMAÑO, o **Ctrl +** / **Ctrl −** |
| El plug-in muestra un aviso en lugar de la consola | Instala Microsoft Edge WebView2 Runtime. Mientras tanto, usa **ABRIR EN EL NAVEGADOR** |
| El Program cambia solo durante el show | SETTINGS → SISTEMA → PROGRAM CHANGE: elige un canal o IGNORAR |

Los logs están en `%LOCALAPPDATA%\Live Stage\logs`. Inclúyelos cuando informes de un problema.
