# Sonus Live Stage · Guía de uso · versión 1.2.1

Sonus Live Stage es un instrumento de escenario con tres módulos que suenan a la vez:
**PIANO** (hasta 5 capas de muestras), **SYNTH** (4 capas con 4 motores: sustractiva, wavetable, FM · DX7 y D-50)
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
| **Synth** | Editor reorganizado: OSCILADOR + FILTRO → envolventes → barra MOD y pestañas, con una columna GLOBAL para lo que afecta a A–D, y solo se muestran los controles que hacen algo con el motor elegido. Osciladores con mucho menos aliasing en notas agudas (sección 6). |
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
   - El indicador **MIDI** de la barra de estado se pone verde.
   - Si lo desconectas y lo vuelves a conectar, Live Stage lo reabre solo.
3. **Muestras:** en **LIBRARY → SAMPLE SOURCES**:
   1. elige **CARPETA** (o **ARCHIVO** para un solo instrumento);
   2. pulsa **EXPLORAR…** y selecciona la carpeta, o escribe la ruta (por ejemplo `D:\Samples`);
   3. pulsa **AÑADIR**.

   Las muestras originales nunca se copian ni se modifican. La primera carga de algunos formatos se convierte a una caché PCM y puede tardar; a partir de ahí, las cargas son rápidas. **PREPARAR BIBLIOTECA** lo hace por adelantado para toda la biblioteca.
4. **Prueba:** pulsa **TECLADO** en la barra de estado (abajo a la derecha) para mostrar el teclado en pantalla, o toca tu teclado.

**Tamaño de la interfaz:** en **SETTINGS → PANTALLA**.
- **AUTO** adapta la consola a la ventana en cualquier resolución.
- **TAMAÑO** (75 % … 150 %) amplía o reduce toda la interfaz: textos, botones, perillas y pantallas. Atajos: **Ctrl +**, **Ctrl −** y **Ctrl 0** para restablecer (**⌘** en Mac).
- **ANIMACIONES:**
  - **ON:** medidores y pantallas a ~30 fps;
  - **REDUCIDAS:** medidores a ~10 fps y sin transiciones;
  - **OFF:** medidores apagados.

  Si el equipo va justo o se traba, usa REDUCIDAS u OFF. El sonido no cambia.
- El selector de tema (**STAGE** / **STUDIO DARK**) cambia el color del chasis. Es el único sitio donde se cambia el aspecto (ya no hay botón de tema en la cabecera).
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
| **Clic derecho** (o pulsación larga en pantalla táctil) | Menú del control, ver abajo |

**Menú del control (clic derecho):** reúne en un solo lugar todo lo que admite una perilla, un fader o un botón:
- **VALOR:**
  - escribe un valor y pulsa **Intro**;
  - **POR DEFECTO** hace lo mismo que el doble clic;
  - **COPIAR** / **PEGAR** pasan un valor de un control a otro. Si las unidades no coinciden, se pega la misma posición del recorrido.
- **MODULACIÓN** (perillas del synth que se pueden modular): las fuentes conectadas, con su cantidad. **×** quita una y **QUITAR TODAS** las quita todas.
- **MIDI · OSC:** el mapeo del control (sección 11).

**Escribir un valor:**
- Al hacer clic, el valor actual queda seleccionado: escribe el nuevo y pulsa **Intro**. **Esc** cancela.
- Un número sin unidad usa la unidad que se está mostrando: si ves «120 ms» y escribes 300, son 300 ms.
- También puedes escribir la unidad: `250 ms`, `1.5 s`, `2k` (2 kHz), `440 Hz`, `-3 dB`, `L30` / `R20` / `C` (panorama), `ON` / `OFF`. Vale la coma o el punto decimal.
- Si el texto no se entiende, el recuadro se marca en ámbar y sigue abierto para corregirlo.
- Los valores fuera de rango se ajustan al mínimo o máximo del parámetro.
- **Volúmenes (0–100):**
  - MASTER, PIANO, SYNTH, ORGAN, las capas de piano y las capas del synth se leen de 0 a 100, la posición en su recorrido real; escribe 0–100 igual que lo ves;
  - el sonido y lo guardado no cambian;
  - la ganancia unidad se lee como **67**, porque el recorrido llega por encima de ella;
  - las ganancias y EQ siguen en dB y los medidores en dBFS.

**Navegación**
- **Barra superior:** los instrumentos **PERFORM · PIANO · SYNTH · ORGAN**.
- **Barra lateral izquierda:** las herramientas **FX/MIX · ZONES · LIBRARY** y, abajo y separado, **SETTINGS** (SETUP).
- **Barra de estado (abajo):**
  - muestra **MOTOR** (conectado o no), **ENLACE** (LIVE o HTTP), **MIDI** (puertos abiertos), **VOICES**, **DSP**, **XRUN** y **PEDAL**;
  - a la derecha están los conmutadores **MAP** y **TECLADO**;
  - si la ocultas en SETTINGS → SISTEMA, solo aparece cuando hay un problema: motor desconectado, audio reintentando, XRUN o DSP al límite.
- La interfaz elige sola una densidad según el tamaño de la ventana: **COMPACT** (ventanas pequeñas y plugin), **STANDARD** o **EXPANDED** (pantallas grandes). SETTINGS → PANTALLA muestra cuál está activa.

**Cabecera (siempre visible)**

| Control | Qué hace |
|---|---|
| PERFORM · PIANO · SYNTH · ORGAN | Páginas de los instrumentos |
| BPM · EXT · TAP | Tempo maestro en una sola cápsula: el punto parpadea con el pulso; haz clic en el número, escribe el valor y pulsa Enter; **EXT** sigue el **MIDI CLOCK** externo (LED ámbar = esperando, verde = recibiendo) y **TAP** marca el pulso |
| **PANIC** | Botón discreto (contorno gris; se vuelve rojo al pasar el puntero). Apaga todas las notas con un fundido corto (sin chasquidos), suelta el pedal y centra el pitch bend y la rueda de modulación. No espera a cargas ni guardados en curso, y funciona también con un diálogo abierto. El botón confirma cuando el audio lo aplicó; si no llega la confirmación, avisa |
| **TECLADO** (barra de estado, abajo a la derecha) | Muestra u oculta el teclado de 88 teclas en pantalla |
| **Logo** | Abre **ACERCA DE**: versión, licencia, créditos, tu carpeta de datos y el botón **APOYAR** (se abre en tu navegador) |

---

## 3. PERFORM: la página para tocar

PERFORM reúne todo lo necesario en directo. Para la edición profunda, cada módulo tiene un **EDIT ↗** que abre su página.

Los cuatro volúmenes principales están siempre a la vista, a la derecha de la cabecera de su panel: **VOL** de PIANO, SYNTH y ORGAN, y **MASTER**.

**PIANO (izquierda)**
- **Instrumentos:** el selector de categoría con **◀ ▶** recorre los instrumentos, y **BROWSER** abre el buscador (sección 4).
- **Capas L1–L5:**
  - el LED de cada capa la enciende o apaga;
  - pulsa el nombre para cargar otro sonido en esa capa;
  - **×** vacía la capa y la perilla **LEVEL** controla su nivel;
  - debajo del nombre aparecen su rango de teclas y, si existe, su desplazamiento (p. ej. `+1 OCT -3 ST`).
- **QUICK EDIT** muestra los ajustes rápidos de la capa seleccionada. El reparto de teclas (KEYZONES) se edita en **PIANO → KEYZONES**; PERFORM ya no lo muestra.

**Centro**
- **Pantalla del Program:**
  - nombre del Program;
  - qué suena en cada módulo, incluido el nombre del preset de synth u órgano (o su origen: USUARIO, D-50…);
  - capas activas y voces sonando.
- **MASTER:**
  - el volumen MASTER está en la cabecera del panel;
  - cada módulo tiene su tecla de encendido y su medidor de salida; en **OUTPUT** están PAN y TUNE;
  - **TRANSPOSE** (±12 semitonos) y **OCTAVE SHIFT** (±2 octavas): pulsa **−** o **+**. La pantalla se ilumina en ámbar cuando no están en 0, para que veas de un vistazo que el teclado está desplazado;
  - **KB TOUCH**: pulsa la tecla para pasar por **LIGHT → NORMAL → HEAVY**. El LED encendido indica la respuesta activa (LIGHT suena fuerte con poca fuerza, HEAVY pide tocar más fuerte);
  - **SOFT REL**: apagado de notas más suave.
- **PROGRAM MEMORY · 16 SLOTS:**
  - 16 Programs en dos bancos: **A** (01–08) y **B** (09–16). Las teclas A / B de la cabecera del panel cambian los pads que se ven; los 16 están precargados, así que cambiar de Program es instantáneo en cualquier banco;
  - cada pad muestra el número y el nombre del Program; el activo se ilumina;
  - un pad **VACÍO** todavía no tiene nada guardado: al pulsarlo se mantiene el sonido actual. Guarda en él con **STORE**;
  - pulsa un pad para recuperar ese Program (MIDI Program Change 1–16 y los mapeos programSlot01–16 también);
  - para guardar: **STORE** y después el pad de destino;
  - **INIT** reinicia el sonido actual sin borrar ningún Program.

**SYNTH (derecha arriba):** categoría con **◀ ▶**, **BROWSER**, **★** (favorito) y las capas **A–D**. **VOL** está en la cabecera y **TIMBRE** en el panel.

**ORGAN (derecha abajo):** **BROWSER**, **ROTARY** (la pantalla indica SLOW o FAST), **DRIVE** y los 9 drawbars; **VOL** está en la cabecera.

> Un **Program** guarda todo: capas de piano con sus muestras y ajustes, synth, órgano, efectos, zonas y sus propios mapeos.
> Si cambias algo y no lo guardas con STORE, el indicador de cambios sin guardar te lo recuerda.

---

## 4. El buscador de sonidos (BROWSER)

El mismo buscador sirve para piano, synth y órgano. Se abre desde **BROWSER** en PERFORM o en la página del módulo.

- **Synth:** solo patches completos (fábrica, editados, usuario). Las voces DX7, los timbres MT-32 y los patches D-50 no aparecen aquí: se eligen en **SYNTH → FUENTE** de una capa FM · DX7 o D-50 (v46).
- **Columna izquierda (filtros):**
  - **ORIGEN:** fábrica, editado, usuario, sonidos del piano (**DEL ARCHIVO** / **GUARDADO**) y performances;
  - **QUÉ REEMPLAZA** (piano): performances completas o sonidos para una capa;
  - **CARTUCHOS / BANCOS** (synth, sección VOCES POR CAPA): cada cartucho DX7 o banco MT-32 por separado;
  - **★ FAVORITOS** y **⟲ RECIENTES**;
  - **CATEGORÍAS** (tipos de sonido) y, separadas debajo, las **COLECCIONES** (DX7, D-50, MT-32…);
  - **MOTOR / FORMATO** y **ETIQUETAS**.
- **Cada fila** muestra solo lo útil:
  - una **barra de color** a la izquierda indica qué reemplaza: ámbar = patch completo, cian = solo una capa (las voces de capa dicen además **→ CAPA A–D**);
  - el origen aparece solo cuando no es de fábrica (USUARIO, DX7, D-50…);
  - a la derecha, el motor o la fuente;
  - **EN USO** marca el sonido cargado ahora.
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
  - el nombre, los **motores** que usa (chips) y la categoría;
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
| **PATCH A–D** (presets de fábrica, de usuario y patches D-50) | Reemplaza todo el synth: las 4 capas, macros, LFO, modulación y efectos. Un patch **D-50** se carga entero en la capa A con el motor D-50 (Upper + Lower, key mode, chorus, EQ y reverb) y apaga B–D |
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
  - **◀ ▶** recorren los 128 presets de fábrica (ver «Banco de fábrica» más abajo);
  - **BROWSER** abre el buscador y **★** marca favorito;
  - **GUARDAR** crea un **preset nuevo de usuario** o guarda la edición sobre el preset de fábrica (el original se puede restaurar);
  - **PRESETS** abre el gestor de tus presets del synth:
    - **CREAR:** guarda el sonido actual como preset nuevo, o **NUEVO DESDE CERO** (dos clics) para empezar un patch vacío;
    - **EDITAR:** **CARGAR Y EDITAR** abre el preset en el editor con sus 4 capas; después **GUARDAR CAMBIOS** lo sobrescribe;
    - **RENOMBRAR**, **DUPLICAR** y **BORRAR** (pide confirmación) en cada preset de la lista;
  - el nombre del preset de usuario aparece en esta pantalla y en PERFORM, también tras reiniciar o recuperar un Program.
  - a la derecha, **VOL** es el volumen del synth (0–100);
  - **INIT PATCH** empieza un patch desde cero:
    - reinicia por completo las 4 capas: A queda con una onda SAW básica y B–D quedan limpias y apagadas;
    - también reinicia macros, matriz, LFO, SEQ, inserts, EQ, efectos y asignaciones;
    - pide **dos clics**: el primero lo arma en ámbar («¿INIT? CONFIRMA») durante 3 s y el segundo lo ejecuta;
    - la pantalla muestra **PATCH NUEVO · SIN GUARDAR** hasta que pulses **GUARDAR**.
- **Banco de fábrica (128 presets):** diseñados desde cero para los cuatro motores, inspirados en sintetizadores clásicos (Juno-60/106, Jupiter-8, Prophet-5, OB-Xa, Minimoog, CS-80, PPG Wave, D-50, JP-8000…) y en ideas modernas de wavetable.
  - **Categorías:** BASS, LEAD, PAD, STRINGS, BRASS, KEYS, BELLS, PLUCK, POLY (sierras, stabs y acordes), SEQ (usan el secuenciador interno), VOX y FX.
  - Usan las funciones nuevas: unison con STACK (quintas, octavas, acordes), morph espectral y distorsión de fase en WAVETABLE, modulación por voz y transitorios de ataque. Algunos combinan una voz **DX7** con una capa analógica. Ninguno usa MT-32, que necesita las ROMs del usuario.
  - Los efectos van en el **RACK DEL SYNTH** (reverb, delay sincronizado al tempo, chorus o phaser); los chorus tipo Juno están en los INSERTS de la capa.
  - Todos tienen el mismo volumen percibido y las mismas **macros**: **MACRO 1** brillo (abre el filtro), **MACRO 2** movimiento (morph de la wavetable o resonancia), **MACRO 3** ataque más lento y release más largo, **MACRO 4** carácter (drive).
  - **Al actualizar desde el banco anterior** (una sola vez, con copia `.before-v40.bak` de cada archivo):
    - las ediciones guardadas sobre presets de fábrica antiguos pasan a **presets de usuario** con «(v38)» en el nombre;
    - los favoritos, etiquetas y contadores de uso de los presets de fábrica antiguos se descartan, porque los números ahora son otros presets;
    - los Programs que usaban un preset de fábrica suenan igual que antes (guardan el sonido completo) y muestran su nombre antiguo con la marca **BANCO V38**.
- **INIT de cada capa:** cada pestaña A–D tiene su botón **INIT**, que también pide dos clics. Devuelve solo esa capa a una onda SAW básica: oscilador, filtro, envolventes, SEQ, inserts, EQ y su LFO. Las demás capas no cambian. **COPY / PASTE** copian una capa a otra.
- **Estructura de la página (v47):** todo cabe en una pantalla, sin desplazarse.
  - **Arriba**, la barra del patch: encendido, **◀ ▶**, pantalla del patch, BROWSER, ★, GUARDAR, PRESETS, INIT PATCH y VOL.
  - **Columna izquierda** (siempre a la vista, en cualquier página o capa):
    - **CAPAS A–D**, cada una con LED, motor, rango de teclas, **LEVEL** (0–100), medidor e **INIT**;
    - **COPY / PASTE**;
    - **GLOBAL · A–D** (afecta a las cuatro capas): **MAC 1–4** (macros; se asignan arrastrando su chip M1–M4 a un knob), **GAIN**, **BRIGHT**, **PAN**, **TUNE**, **WHL CUT**, **WHL AMP** y los medidores de pitch bend (**PB**) y rueda (**MW**);
    - **MODULACIÓN**: todas las fuentes arrastrables (LFO A–D, control, por voz y **M1–M4**). El LFO de la capa activa aparece resaltado.
  - **Pestañas del editor (3 en SUSTRACTIVA y WAVETABLE):** **FUENTE · FILTROS · AMP** · **EXPRESIÓN · MOD · SEQ** · **INSERTS / EQ**. A la derecha se indica la capa en edición y su motor. El synth recuerda la última pestaña (si guardaba una pestaña antigua, abre la página que ahora la contiene).
  - **FUENTE · FILTROS · AMP:** tres columnas en el orden de la señal; cada una tiene arriba sus propias sub-pestañas, que recuerdan la última elegida:
    - **1 · FUENTE:** motor, forma de onda o wavetable y **OSC A** (pantalla, MEZCLA, PULSO o WAVETABLE y **AFINACIÓN**) · **OSC B · C** (mezclador y los dos osciladores extra) · **UNISON**. El LED de OSC B · C y de UNISON se enciende si están en uso;
    - **2 · FILTROS:** **FILTRO 1** (tipo, pantalla, knobs y su **envolvente de filtro**) · **FILTRO 2 · SHAPER** (filtro 2 y waveshaper);
    - **3 · AMPLIFICADOR:** gráfica y faders **A D S R**, VEL→AMP, **LEVEL, PAN y GAIN** de la capa y el motor ANALOG / DIGITAL de la envolvente.
  - **EXPRESIÓN · MOD · SEQ:** los cuatro **LFO** y la **matriz** de conexiones (si hay muchas, solo la lista se desplaza dentro de su recuadro); rueda de modulación, ATTACK TRANSIENT, DYNAMICS y **MODE · GLIDE**; y el **secuenciador** abajo, con los 16 pasos (▲ valor ▼ · ACC · SLD · REST).
  - **INSERTS / EQ:** EQ de la capa y sus efectos de inserción.
  - Los títulos de los recuadros quedan dentro del recuadro, en su primera línea (antes se dibujaban sobre el borde y la línea los cruzaba).
- **Capas A–D:** cada capa tiene su propio motor. El editor sigue el recorrido de la señal, con un color por etapa:

| Tarjeta | Qué contiene |
|---|---|
| **1 · OSCILADOR** (ámbar) | Arriba, los botones del **motor** (**SUSTRACTIVA**, **WAVETABLE**, **FM · DX7**, **D-50**) y la **forma de onda** (agrupada en CLÁSICAS, ANALÓGICAS, ENSEMBLE, DIGITALES y ADITIVAS) o la **wavetable** (con **IMPORTAR** a su lado). Debajo, la **pantalla OSC** grande con la forma que suena (en las wavetables, el ciclo real en la posición elegida, con morph y distorsión) y, a su lado, solo los controles que usa la onda o el motor: **MEZCLA** (SAW / PULSE / SUB / NOISE en JUNO, JUPITER y TRIPLE VCO), **OSC 2**, **PULSO** (PW, PWM), **WAVETABLE**, **MORPH ESPECTRAL** y **DISTORSIÓN DE FASE** |
| **2 · FILTRO 1** (cian, a la derecha del oscilador) | 15 tipos agrupados (SVF 12 dB, ladder y SVF 24 dB, K35, DIODE, COMB +/−, VOWEL), sus knobs y **DRIVE** (saturación antes del filtro) |
| **ENVOLVENTE DE FILTRO** | Gráfica, AMOUNT y los faders **A D S R** |
| **3 · AMPLIFICADOR** (verde) | Envolvente de amplitud con faders **A D S R**, VEL→AMP y **LEVEL, PAN y GAIN** de la capa |

  - **DX7, MT-32 y D-50:** el sonido sale de su propia voz (operadores y envolventes del DX7, timbre del MT-32, patch del D-50), así que no usan el filtro ni las envolventes del synth.
    - **FM · DX7 (v48)** tiene tres pestañas. La primera, **DX7 · VOZ Y OPERADORES**, reúne en una sola pantalla el motor, la voz, la **AFINACIÓN** y la **SALIDA** arriba; en medio, los datos globales de la voz (nombre, algoritmo, feedback…), la **PITCH EG** y el **LFO**; y debajo, los **6 operadores**. Después vienen **EXPRESIÓN · MOD · SEQ** e **INSERTS / EQ**.
    - **D-50** tiene cuatro pestañas: **D-50 / PATCH** (motor, AFINACIÓN, cartuchos y patches, SALIDA), **D-50 EDIT**, **EXPRESIÓN · MOD · SEQ** e **INSERTS / EQ**.
    - La tarjeta de la voz es compacta: pantalla con el nombre, **◀ ▶** para pasar a la voz anterior / siguiente del cartucho el cartucho, el buscador e **IMPORTAR .SYX**.
    - **VOCES ▾** (DX7) abre la lista encima del editor; al escribir en el buscador se abre sola con los resultados. Sigue abierta mientras pruebas voces y se cierra con **Esc**, con **✕** o con un clic fuera.
  - **Recursos:** una capa apagada no recibe notas ni consume CPU (tampoco sus efectos de inserción). El emulador **MT-32** (solo para patches antiguos con timbres MT-32) solo se carga mientras una capa encendida lo usa, y se libera al cambiar de motor o apagar la capa; al encenderla tarda unos milisegundos en estar listo.
  - Los motores que se quitaron (FM 2-OP, FM4, LA HYBRID y LA32) se convierten solos al abrir un patch antiguo: FM 2-OP y FM4 pasan a SUSTRACTIVA con un OSC B en modo FM, LA HYBRID a WAVETABLE y LA32 a SUSTRACTIVA con ladder.
  - Los osciladores trabajan a **doble frecuencia de muestreo** internamente: las notas agudas suenan limpias, sin frecuencias espurias metálicas.
  - **UNISON (página FUENTE, debajo del oscilador):** en SUSTRACTIVA y WAVETABLE el unison va **dentro del oscilador**: hasta **16 copias** del oscilador principal en una sola voz, así que no gasta polifonía (8 notas con 16 copias siguen siendo 8 voces). Las copias comparten filtro y envolventes; OSC B y OSC C suenan una sola vez.
    - **VOICES:** número de copias (1-16). Con DETUNE en 0 suenan en fase, al mismo volumen que una sola.
    - **DETUNE:** desafinación de las copias de los extremos, en cents.
    - **SPREAD:** reparto estéreo. Con SPREAD en 0 el sonido es mono.
    - **POWER:** curva del detune. Positivo junta las copias interiores cerca de la nota (centro limpio, bordes anchos); negativo las abre todas.
    - **BLEND:** volumen de las copias desafinadas frente a la central. En 0 solo queda la copia central (con un número impar de copias).
    - **FRAMES:** en una tabla de varios frames, cada copia lee un frame distinto alrededor del MORPH. Cada copia tiene entonces su propio ciclo preparado (la memoria, ~4 MB por capa, solo se reserva mientras una capa encendida usa FRAMES).
    - **STACK:** afina cada par de copias a un intervalo: NORMAL, CENTRO -1 / -2 OCT, OCTAVA, 2 OCTAVAS, QUINTA, 2 QUINTAS, ACORDE MAYOR / MENOR, ARMÓNICOS y ARM. IMPARES.
    - **DX7** y **MT-32** no tienen unison (como los instrumentos originales): la sección no aparece en sus capas. Los ruidos (NOISE, PINK) tampoco hacen unison.
  - **Pantalla OSC (wavetables):** los botones **2D / 3D / ESPECTRO** de su esquina cambian la vista:
    - **2D:** dos ciclos de lo que suena, con el morph espectral y la distorsión de fase ya aplicados;
    - **3D:** todos los fotogramas de la tabla en perspectiva (el primero delante) y el actual iluminado en su posición;
    - **ESPECTRO:** los armónicos 1–64 del ciclo actual, en dB (0 dB = el más fuerte).
    - Con el motor **WAVETABLE**, **arrastra la pantalla en vertical** para mover la **POSICIÓN** (**Mayús** para ajuste fino). La pantalla muestra el valor de los knobs, sin la modulación.
  - **MORPH ESPECTRAL y DISTORSIÓN DE FASE (motor WAVETABLE, tarjeta OSCILADOR):** cambian cómo se lee la tabla. Con los dos en **OFF** la tabla suena exactamente como antes; sus knobs se ven atenuados y la tarjeta no cambia de tamaño al elegir un tipo.
    - **MORPH ESPECTRAL:** cada voz reconstruye su ciclo a partir de los armónicos de la tabla, con **TIPO** y **AMOUNT**:
      - **VOCODE** y **FORM SCALE** desplazan los formantes sin cambiar la afinación;
      - **HARM SCALE** separa o junta los armónicos y **INHARM SCALE** los estira hasta sonar a campana;
      - **SMEAR** difumina los armónicos y **RANDOM AMP** cambia su nivel al azar (AMOUNT recorre 16 combinaciones);
      - **LOW PASS** y **HIGH PASS** son filtros perfectos sobre los armónicos;
      - **PHASE DISP** gira sus fases (sonido hueco, tipo «láser»);
      - **SHEPARD** funde el ciclo con su octava superior;
      - **SKEW** hace que cada banda lea otro fotograma (solo en tablas de varios fotogramas).
      - En VOCODE, FORM SCALE, HARM SCALE, INHARM SCALE y PHASE DISP el centro de AMOUNT no cambia nada.
    - **DISTORSIÓN DE FASE:** dobla la fase con la que se lee el ciclo, con **TIPO**, **AMOUNT** y **FASE** (dónde empieza el efecto dentro del ciclo):
      - **SYNC** (como un hard sync) y **FORMANT** (sync con ventana, sin chasquido);
      - **QUANTIZE** (escalones, tipo bitcrusher), **BEND** y **SQUEEZE** (aceleran una parte del ciclo);
      - **PULSE** (lee el ciclo en una parte del periodo y deja el resto en silencio).
      - En SYNC, BEND y SQUEEZE el centro de AMOUNT no cambia nada.
    - Los dos **AMOUNT** son destinos de modulación, también por voz (por ejemplo VELOCITY → SPECTRAL con LOW PASS: las notas suaves suenan más oscuras).
    - Al mover el AMOUNT o la posición, el ciclo nuevo entra con un fundido de 5 ms (sin clics). Con morph espectral, todas las copias del unison comparten el ciclo de la voz, así que **FRAMES** no se aplica.
    - El morph espectral solo calcula mientras algo cambia (AMOUNT, posición, tabla o nota): con los controles quietos no cuesta más que la tabla normal.
  - **Rendimiento (WAVETABLE):** como en Vital, cada voz prepara **un ciclo** de la tabla (la posición, el nivel de detalle para su nota y el morph espectral ya aplicados) y las copias del unison solo lo leen. Referencia en un núcleo, 48 kHz, sin efectos: 2 capas × 6 notas × 8 copias ≈ 9 % (también con FRAMES, morph espectral o la posición moviéndose: 10–12 %); con 16 copias ≈ 13 % (antes 57 % y 108 %). Las distorsiones de fase añaden algo de coste por copia (BEND ≈ +7 % en ese mismo ejemplo).

### OSC B · C y FILTRO 2 · ENV (motores SUSTRACTIVA y WAVETABLE)

- **OSC B·C** (primera pestaña inferior): la **MEZCLA** (nivel del oscilador principal, **RING A×B** y **FM C→B**) y dos osciladores más, **OSC B** y **OSC C**. Cada uno tiene su **modelo**:
  - **CLASSIC** (pulso → saw → doble saw, con ancho y sub), **SINE** (8 formas, feedback, fold), **WAVETABLE** (cualquier tabla, posición y formante), **FM** (ratio, índice, feedback), **STRING** (cuerda pulsada / frotada), **NOISE** (correlación y tono) y **SUPER** (7 saws);
  - OCTAVA, SEMITONOS, FINO, NIVEL y **SYNC** al oscilador principal.
- **FILTRO 2·ENV** (segunda pestaña):
  - **FILTRO 2** con los mismos 15 tipos, en **SERIE** (FILTRO 1 → WAVESHAPER → FILTRO 2) o en **PARALELO**;
  - **WAVESHAPER** de 8 curvas (SOFT, HARD, ASYM, SINE, FOLD, DIGITAL, FUZZ, RECT) con DRIVE;
  - **ENV AMP** y **ENV FILTRO** con dos motores: **ANALOG** (la de siempre) o **DIGITAL** (tiempos lineales con forma por etapa: RÁPIDA, LINEAL, LENTA).
- **LFO:** 8 formas (incluye RAMP ↓ y ENV), **DEFORM**, **FASE** de inicio, **FASE AL AZAR** y **UNIPOLAR**.

### Editores DX7 y MT-32

- Con el motor **FM · DX7**, la página **DX7 · VOZ Y OPERADORES** edita la voz completa: nombre, algoritmo, feedback, transposición, operadores encendidos y, por operador, nivel, coarse / fine, detune, modo, velocidad, envolvente (R1–R4, L1–L4) y escalado; además la PITCH EG y el LFO. Suena al instante y se guarda con el patch.
- En una capa antigua con un timbre MT-32, la pestaña **PARCIALES · MT-32** edita el timbre completo: estructuras de los parciales, parciales encendidos y, por parcial, WG, pitch env, LFO, TVF y TVA.
  - **EDITAR ESTE TIMBRE** copia el timbre de la ROM para editarlo; **VOLVER A ROM** vuelve al timbre original.
  - Los motores DX7 (msfa / Dexed) y MT-32 (Munt) no se modifican: el editor solo cambia los datos de la voz, como un editor por sysex.
### D-50 (v48: motor D-50 por capa)

- El cuarto motor se llama **D-50** (antes LA · MT-32). Toca los patches con un motor LA propio del D-50 (PicoFaceD5, GPL-3.0, en `third_party/picofaced5`). Es el **único** motor del D-50: reproduce los patches y permite crear los tuyos.
- **Al elegir D-50** en una capa, la capa empieza con un patch **INIT** listo para sonar y editar, y la página **D-50 / PATCH** muestra los cartuchos. Ya no hay selector TIMBRES MT-32 / PATCHES D-50.
- **Un patch de la lista se carga en la capa que estás editando** (las demás capas no cambian). Se toca completo: Upper y Lower, key mode (WHOLE, DUAL, SPLIT, SEPARATE…), split, chorus, EQ y reverb.
- Los patches D-50 de la **LIBRERÍA** general siguen cargándose como sonido completo (reemplazan las cuatro capas).
- **MT-32 (antiguo):** los patches guardados con un timbre MT-32 siguen sonando con Munt (sin cambios) y la página lo avisa; para usar el D-50, carga un patch de la lista o pulsa **INIT**. Los timbres MT-32 necesitan las ROMs del MT-32 (`MT32_CONTROL.ROM` + `MT32_PCM.ROM` en `roms/mt32`).
- **Cartuchos:**
  - cada carpeta con un banco `.syx` del D-50 es un cartucho y aparece con el nombre de la carpeta (por ejemplo **PN-D50-01**). Los `.Bnk` y `.mid` de la misma carpeta se ignoran;
  - se leen de `roms/` del proyecto (también subcarpetas) y de `%LOCALAPPDATA%\Live Stage\roms\d50`. Si el mismo banco está dos veces, aparece una sola;
  - **INSTALAR .SYX** instala uno o varios bancos como cartuchos de usuario;
  - **INSTALAR CARPETA** instala de una vez una carpeta de cartuchos: cada `.syx` toma el nombre de la carpeta que lo contiene;
  - un cartucho instalado no reemplaza a otro del mismo nombre. Los de usuario llevan ★ en la lista.
- **Crear y guardar:**
  - **INIT** carga un patch nuevo desde cero: WHOLE, dos parciales de sierra (S + S), filtro abierto, envolvente de órgano y un poco de reverb Small Hall;
  - edítalo en **D-50 EDIT** (o cualquier patch cargado);
  - **GUARDAR…** abre una fila con cartucho de usuario (o **NUEVO CARTUCHO…**), posición (11–88) y nombre (18 caracteres). El patch se escribe en `%LOCALAPPDATA%\Live Stage\roms\d50\<cartucho>\<cartucho>.syx`, un volcado SysEx del D-50 que otros editores y el propio D-50 pueden leer. Un cartucho nuevo empieza con 64 patches INIT;
  - los cartuchos del proyecto (tus originales en `roms/`) nunca se modifican;
  - el patch también se guarda dentro del preset del synth (**GUARDAR** de la barra) y de los Programs.
- **Polifonía (v59):** el D-50 original descartaba la nota nueva cuando se le acababan las voces. Aquí la nota nueva toma la voz de la nota más antigua, así que con el pedal pisado y muchas notas, la última siempre suena. El número de notas por capa sale de las voces configuradas (SETTINGS) repartidas entre las capas de synth encendidas.
- **D-50 EDIT** edita el patch: nombre, key mode, split, balance, volumen, reverb, salida, bender, shift / fine de Upper y Lower y portamento; por tono, estructura, P-ENV, LFO 1–3, EQ y chorus; por parcial, WG, TVF y TVA. Suena al instante.
- **Interpretación (v47), como en el D-50:**
  - el pitch bend usa el **rango del patch** (BENDER, 0–12 semitonos), no el del synth;
  - el **aftertouch** llega a los parciales y a la afinación según el patch;
  - el pedal respeta el **Hold Mode** del patch (U, L o U + L) en SPLIT y SEPARATE.
- **Salida (v47):** el motor calcula a 32 kHz, como el D-50, y se convierte a la frecuencia de la tarjeta con un filtro sinc de 32 coeficientes: plano hasta ~12,5 kHz y sin imágenes audibles por encima de 16 kHz. Antes, el filtro perdía 3,6–4,4 dB a 12 kHz y apagaba los brillos.
- **ROMs de ondas:** las parciales sintéticas suenan sin ROM. Las parciales **PCM** necesitan las ROM de ondas del D-50 (IC30 + IC29, o un volcado combinado) en `roms/d50` de la instalación o de los datos de usuario; se comprueban por CRC32 al arrancar. Sin ellas, las parciales PCM quedan mudas: la lista marca esos patches con **PCM · MUDO** y el editor lo avisa. El EPROM de programa (`D50-v1.06.bin`) no hace falta. El programa no incluye datos de Roland.

### Wavetables (Surge, Vital y .wt)

- El selector de wavetable tiene tres grupos: **FÁBRICA**, **SURGE XT** (28 tablas incluidas, de Surge XT, GPL-3) e **IMPORTADAS**.
- En **FUENTE**, con el motor **WAVETABLE**, la onda **WAVETABLE** del modo SUSTRACTIVA o un OSC B / C en modo WAVETABLE, pulsa **IMPORTAR** y elige un archivo **.vitaltable** (Vital) o **.wt** (Surge y formato compatible).
- La tabla se guarda en la carpeta de datos del usuario y aparece bajo **IMPORTADAS**, con su número de fotogramas. Sigue disponible tras reiniciar y en todos los programas.
- Se admiten las fuentes de Vital **Wave**, **Line** y **Audio File**, con interpolación por tiempo o espectral. Los modificadores (Phase, Wave Window, Frequency Filter…) se ignoran y se avisa al importar.
- Las tablas animadas (varios fotogramas) se recorren con el knob **POSICIÓN** del OSCILADOR, que puedes modular como cualquier otro knob (LFO, MATRIZ, rueda **WT MORPH**). En las tablas de un solo fotograma ese knob es **MORPH**, una mezcla hacia la tabla siguiente.
- La pantalla OSC dibuja la tabla real en la posición elegida.
- El banco admite hasta **192 tablas** entre las de fábrica, las de Surge y las importadas.
- **Pestañas inferiores:**
  - **OSC B·C** y **FILTRO 2·ENV** (o el editor DX7 / MT-32);
  - **LFO** y **MATRIZ** (modulación);
    - Arrastra una fuente de la barra **MOD** (o una macro desde su asa **⠿** en GLOBAL) a un knob, o créala en la MATRIZ.
    - Las fuentes **globales** (rueda, bend, aftertouch, LFO A–D, RANDOM, macros) mueven el knob para toda la capa.
    - Las fuentes **POR VOZ** dan un valor distinto a cada nota: **VELOCITY**, **KEY**, **AMP ENV**, **FILTER ENV**, **VOICE LFO** (la LFO de la capa, que vuelve a empezar en cada nota) y **VOICE RAND** (un valor al azar por nota).
    - Llegan a cutoff, nivel, pan y pitch, y también a resonancia, FILT ENV, filtro 2, DRIVE, SHAPER, HPF, MORPH / POSICIÓN, PW, OSC2, los niveles de OSC A / B / C, RING, FM C→B, P1–P3 de OSC B y C, FINE y los tiempos de las dos envolventes. Por ejemplo: velocidad → ataque más lento en las notas suaves, o VOICE RAND → FINE para una afinación distinta en cada nota.
    - El resto de knobs (glide, unison, efectos de la capa…) solo aceptan fuentes globales.
    - Las fuentes por voz solo existen en **SUSTRACTIVA** y **WAVETABLE**. En **DX7** y **MT-32** la velocidad y las envolventes las gestionan sus operadores o su timbre; ahí se usan fuentes globales (nivel, pan, FINE).
    - **VOICE LFO** usa la forma, la velocidad, el retardo y el fade de la LFO de la capa (LFO A para la capa A…), y necesita esa LFO encendida.
  - **EXPRESIÓN** (rueda, aftertouch, transitorios);
  - **VOICE** (poly / mono / legato, glide);
  - **SEQ** (secuenciador de 16 pasos) e **INSERTS**: la EQ y los 6 efectos propios de la capa (los efectos compartidos están en **FX RACK**, sección 9).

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

### Efectos del synth y del órgano: INSERTS y RACK

Cada módulo (PIANO, SYNTH, ORGAN) tiene **arriba una barra de secciones** con cuatro pestañas: **EDITOR**, **KEYZONES**, **FX RACK** y **LIBRERÍA** (la barra lateral izquierda es solo la de la aplicación: FX/MIX, ZONES, LIBRARY y SETUP). A la derecha de esa barra están el enlace a la vista general (**TODAS ↗** o **FX / MIX ↗**) y el medidor de salida del módulo.

**LIBRERÍA** abre el buscador de sonidos del módulo dentro de la misma vista, sin ventana encima. Con **ESC** o **×** vuelves a la sección donde estabas (por ejemplo, FX RACK).

En el synth hay dos niveles de efectos:

| Dónde | Qué es | De quién |
|---|---|---|
| **EDITOR › INSERTS** (cada capa) | EQ + 6 efectos en serie | **solo de esa capa**: cada capa A–D tiene los suyos |
| **FX RACK** (RACK DEL SYNTH) | EQ sobre la mezcla + 5 slots de cualquier efecto; la vista **MEZCLADORA** decide cuánto de cada capa entra a cada slot (cada slot devuelve su efecto sumado a la mezcla) | **compartido por las 4 capas** |

- **FX RACK** tiene dos vistas, arriba a la izquierda: **EFECTOS** (la EQ y los 5 slots con sus ajustes) y **MEZCLADORA**.
- **La cadena** (en EFECTOS, arriba): muestra el orden de la señal, **IN → EQ → 1 … 5 → OUT**:
  - **arrastra** un slot sobre otro para moverlo, con sus ajustes y sus envíos (con el teclado: **Alt + ← / →**);
  - el LED de cada slot lo enciende o lo apaga;
  - un clic en el nombre lleva al panel del slot.
- Los slots vacíos ocupan una columna estrecha y los que tienen efecto se reparten el resto del ancho.
- Un slot apagado, o un canal de la MEZCLADORA apagado, se ve atenuado pero sigue editable. Al pasar el ratón o enfocarlo vuelve a verse normal.
- **MEZCLADORA** muestra un canal por capa, como una mesa de mezclas: las 4 capas del synth (A–D) o las 5 capas del piano. Cada canal tiene, de arriba abajo:
  - **ON** y **GAIN** de la capa;
  - **ENVÍOS**: una perilla por slot del rack, con el número y el efecto del slot (por ejemplo «1 REVERB»). Las de slots vacíos o apagados se ven atenuadas y no suenan;
  - **PAN**;
  - el fader **VOL** (solo volumen) con su medidor.
- El sonido directo de la capa sale siempre por el fader; los envíos solo deciden cuánto entra a cada efecto.
- Para poner una reverb solo en la capa B: añade una REVERB a un slot del rack y, en **MEZCLADORA**, deja el envío de ese slot en 0 % en A, C y D.
- El rack se guarda con el preset de usuario y con el Program.
- El órgano es una sola capa y no tiene vista MEZCLADORA: cada slot ocupado muestra bajo su selector la perilla **ENVÍO** (cuánto del órgano entra a ese efecto).
- **Efectos de envío antiguos:** las versiones anteriores tenían además un juego de efectos de envío por módulo (SYNTH BUS / ORGAN BUS). Ya no existen: al cargar un preset, Program o patch D-50 que los usaba, cada efecto activo pasa a un slot libre del rack con los mismos ajustes y envíos, y suena igual.
  - Si un efecto antiguo no tenía envío desde ninguna capa (no sonaba), se apaga sin ocupar slot. Era el caso de los presets de fábrica del banco anterior.
  - Si el rack ya tiene los 5 slots ocupados, el efecto antiguo sigue sonando y **FX RACK** lo avisa con un botón **QUITARLO**.
- Al apagar un efecto, su cola termina de sonar sin cortes.
- Los efectos globales para todo el sonido están en **MASTER RACK** (FX / MIX). Su vista **MEZCLADORA** tiene un canal por módulo (PIANO, SYNTH, ORGAN) con sus envíos a los 5 slots master, PAN y fader.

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
- El teclado en pantalla (TECLADO) siempre toca todo.
- La rueda de modulación, el pitch bend y el aftertouch siguen siendo globales: afectan a todos los módulos.
- Si una entrada no tiene ninguna regla, el panel avisa «Sin regla (no suenan)».

---

## 11. Mapear controles MIDI y OSC

1. Pulsa **MAP** en la barra de estado (abajo a la derecha): los controles mapeables se resaltan.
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
| Cartuchos de patches D-50 (`.syx`) | SYNTH → capa D-50 → **D-50 / PATCH** → **INSTALAR .SYX** o **INSTALAR CARPETA** (cada carpeta = un cartucho), o copia las carpetas en `%LOCALAPPDATA%\Live Stage\roms\d50` |

**SF2 y SFZ**
- Los bancos SF2 con varios presets piden en el buscador cuál cargar (**ELEGIR PRESET…**).
- **Envolvente y filtro del archivo:** si un SF2 o SFZ define su propio ataque, decay, sustain, release o filtro paso bajo, Live Stage los aplica al cargarlo. El mensaje de carga lo indica con «· envolvente del archivo». Lo que el archivo no define conserva los valores de Live Stage. Si después guardas un sonido para ese archivo, se usan tus ajustes.
- Los **SF2** se leen directamente del archivo, sin caché: cargan en milisegundos y no ocupan espacio extra en disco. Se admiten bancos de hasta 1 GB de audio.
- Los **SFZ** usan WAV de 16 bits, 24 bits o float. Se cargan en paralelo y quedan en la caché PCM para la siguiente vez.

Sin ROMs del MT-32, los timbres MT-32 no suenan (se pueden editar y guardar igualmente). Los patches D-50 no las necesitan.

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
  - **RESTAURAR** recupera la edición. El archivo pasa a `session/recovery-archive/`, no se borra.
  - **MÁS TARDE** (o cerrar el diálogo con × / Esc) no borra nada. El aviso **RECUPERAR** de la cabecera vuelve a abrirlo, y se ofrece en cada arranque hasta que decidas.
  - **DESCARTAR…** pide confirmación y borra el autoguardado. Si no se puede borrar, lo dice y la recuperación sigue disponible.
  - Si la app vuelve a cerrarse de forma inesperada con una recuperación pendiente, la anterior se guarda en `session/recovery-archive/`: nunca se sobrescribe.
- **Teclado en pantalla:** cada dedo o puntero se sigue por separado. Al ocultar el teclado, cambiar de ventana o pasarla a segundo plano, sus notas se sueltan (sin PANIC ni afectar a otros teclados). Si se pierde la conexión al soltar una tecla, la nota se libera al reconectar.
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
