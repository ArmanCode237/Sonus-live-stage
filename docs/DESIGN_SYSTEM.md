# Design System — Sonus Live Stage

Referencia de la interfaz React (`webui/`). Los recursos compilados están en `ui/app/` y se generan con `npm run build`. Este documento describe el estado tras la etapa v41. Lo que falta consolidar está al final.

## 1. Principios

- **Un instrumento, no una web.**
  - Chasis, secciones de metal, teclas de goma con LED y pantallas OLED.
  - Sin glassmorphism, sin sombras exageradas y sin tarjetas de dashboard.
- **Dos temas, una geometría.**
  - `stage`: chasis rojo, secciones grafito, LED rojos.
  - `studio` (Studio Dark): consola gris azulada.
  - Solo cambian los tokens de color de `theme.css`; tamaños, rejillas y posiciones son idénticos.
- **El motor es la única fuente de estado.** La interfaz presenta y envía; no reinterpreta valores. Las conversiones visuales, como el volumen 0–100, viven en `params/spec.ts` y siempre tienen inversa.
- **Nunca contenido inalcanzable.**
  - Ante falta de espacio cede primero una lista, luego el cuerpo de un panel y por último la columna de la vista.
  - El documento no hace scroll. Lo comprueba `scripts/layout-audit.mjs`.

## 2. Tokens (`styles/theme.css`)

| Grupo | Tokens | Uso |
|---|---|---|
| Geometría | `--u`, `--gap`, `--ctl-h`, `--radius`, `--knob-sm/md/lg` | Escalan con el alto del lienzo (`--dh`) |
| Shell | `--head-h`, `--rail-w`, `--statusbar-h` | Los fija la densidad (§5) |
| Tipografía (v49: dos familias) | `--font` = `--font-text` (Barlow Semi Condensed 500 / 700 / 800), `--display` = `--mono` (JetBrains Mono) | Interfaz y frases / valores, LCD y OLED. No se usa ninguna otra familia (tampoco en canvas: `EqScreen` dibuja con JetBrains Mono) |
| Chasis | `--chassis*`, `--head-bg`, `--on-chassis`, `--on-chassis-soft`, `--chrome-box`, `--nav-hover` | Cabecera, barra lateral, fondo |
| Secciones | `--section*`, `--panel-edge`, `--panel-shadow`, `--line`, `--line-hi` | Paneles |
| Superficies | `--surface-1` (campos, filas), `--surface-2` (pestañas, pads) y sus `-hi` / `-edge` | Controles planos |
| Selección | `--select-bg`, `--select-edge`, `--focus-ring` | Elemento elegido y foco de teclado |
| LED / estado | `--led`, `--led-glow`, `--green`, `--amber`, `--cyan`, `--red` | Encendido, correcto, aviso, información, error |
| OLED | `--oled`, `--oled-dim`, `--oled-bg`, `--oled-text`, `--oled-line` | Pantallas y barra de estado |
| Sección | `--section-accent` vía `[data-section="piano\|synth\|organ"]` | Piano ámbar, synth cian, órgano `#ff7d5c` |

Regla: un componente nunca escribe un color literal si existe un token para ese papel. Las excepciones históricas (sombras `#000…`, brillos `#fff…`) son de material, no de tema.

## 3. Navegación (tres niveles)

| Nivel | Componente | Clases | Contenido |
|---|---|---|---|
| Instrumentos | barra superior | `.instnav`, `.instnav__link[data-section]` | PERFORM · PIANO · SYNTH · ORGAN |
| Herramientas | barra lateral | `.rail`, `.rail__group`, `.rail__link` | FX / MIX · ZONES · LIBRARY |
| Sistema | pie de la barra lateral | `.rail__group--system` | SETTINGS |
| Estado | barra inferior | `.statusbar`, `.statusbar__item`, `.statusbar__toggle` | motor, enlace, MIDI, voces, DSP, XRUN, pedal · MAP, TECLADO |
| Sección de módulo | columna del módulo | `.module-nav__item` | EDITOR · KEYZONES · FX RACK · LIBRERÍA |

**Estados de navegación:**
- **Activo:** tecla de goma oscura, icono en el color de la sección y, en la barra superior, una línea de acento inferior.
- **Hover:** se oscurece el fondo (`--nav-hover`).
- **Foco:** contorno `--focus-ring`.

**Iconos (`ui/NavIcons.tsx`):**
- Rejilla de 20 × 20, trazo de 1,6 px, uniones redondeadas y `currentColor`.
- Son dibujos propios: no se copian iconos de terceros.

## 4. Componentes

| Componente | Archivo | Variantes | Notas |
|---|---|---|---|
| Panel | `ui/controls.tsx` `Panel` | `section`, `chassis`, `accent` | Cabecera: LED de encendido · título · acciones (a la derecha) |
| Volumen de cabecera | `views/shared/HeadVolume.tsx` | — | `ParamKnob` en fila: etiqueta · knob · lectura 0–100. Va siempre al final de las acciones |
| Knob | `ui/Knob.tsx` | `sm`, `md`, `lg` | Arco de valor (color de la etapa / sección), tapa plana y puntero; lectura editable (Enter / F2 / doble clic en la lectura), menú contextual de mapeo |
| Fader | `ui/controls.tsx` `FaderView` | nivel (pista fina con relleno y tapa plana), drawbar (varilla + tapa de color, acabado plano) | Todo el cuerpo acepta arrastre (zona de agarre invisible) |
| Medidor | `ui/LevelMeter.tsx` | horizontal, vertical, compacto | Escala real −48…+6 dBFS, retención de pico 1,5 s y CLIP 2 s. Nunca se convierte a 0–100 |
| Tecla de hardware | `.btn.hwbtn` | `sm`, `browse`, `primary`, `danger` | Fila plana: punto LED + etiqueta. Misma caja (28 px, radio 4) que `.btn`, `.icon-btn`, segmentados y campos |
| Pad de programa | `views/shared/Programs.tsx` | normal, activo, cargando, STORE | Número + nombre dentro de la tecla |
| Pestañas | `.subnav__item`, `.segmented__item`, `.tabs__tab` | — | El activo usa `--select-bg` / `--select-edge` y un punto LED |
| Categorías | `.settings-cats__item` | — | Título y descripción; el activo lleva una barra LED a la izquierda |
| Pantalla OLED | `Lcd` + `PixelText` | `program-lcd`, `mini-lcd`, `patch-lcd` | Texto en píxeles 5 × 7 (SVG), sin fuentes remotas |
| Diálogo | `ui/Modal.tsx` | — | Portal en `body`, z-index 50, PANIC propio alineado con el de la cabecera |

**Estados comunes:**
- **Activo:** LED encendido o `.is-active`.
- **Seleccionado:** `--select-*`.
- **Deshabilitado:** opacidad 0,42–0,65 y cursor `default` / `progress`.
- **Sección apagada:** `.is-section-off` atenúa todo salvo `.section-keep`.
- **Mapeable (modo MAP):** contorno discontinuo y punto de alcance (`--map-system/module/program/sound`).

## 5. Densidades (`store/density.ts`)

`<html data-density>` se calcula con el tamaño del lienzo de la consola. Es automático y no sustituye el zoom de SETTINGS → PANTALLA, que se aplica antes.

| Densidad | Condición | Cabecera | Barra lateral | Barra de estado |
|---|---|---|---|---|
| `compact` | ancho < 1180 o alto < 700 | 46 px | 60 px | 22 px |
| `standard` | resto | 52 px | 60–76 px (fluida) | 24 px |
| `expanded` | ≥ 1800 × 1000 | 60 px | 80 px | 28 px |

Las vistas siguen usando container queries (`@container console`) para su rejilla. La densidad solo ajusta las dimensiones del shell y la tipografía de navegación.

## 6. Volumen 0–100

- `isVolumeSpec(spec)` reconoce los parámetros de volumen.
- `formatValue` muestra `round(toNorm × 100)`.
- `parseEntry` convierte con `fromNorm(n / 100)`.
- Pasos de teclado / rueda, curva, rango y mapeos: sin cambios.
- Para añadir un volumen nuevo, amplía `VOLUME_IDS` en `params/spec.ts` y su prueba en `spec.entry.test.ts`.

## 7. Cascada CSS (orden de `main.tsx`)

`fonts` → `theme` (tokens) → `components` (geometría) → `views` (rejillas por vista) → `pro-console` (shell y apariencia) → `perform-polish` (PERFORM) → `stage-buttons` → `synth-workspace` → `browser` → `hardware-finish` (materiales) → `viewport-guard` → `value-readout` → `studio-redesign` (refinamientos universales) → **`controls`** (v43: familia única de controles) → `synth-rack` (v44: estructura del SYNTH, solo bajo `.view--synth-rack`).

Sin `!important`. Una regla nueva va en la hoja de su capa, en una sección comentada con su versión.

## 7b. Variante SYNTH (`synth-workspace.css`, sección v41)

- **Alcance:** todo cuelga de `.view--synth-v324`; el resto de páginas conserva el acabado hardware.
- **Variables locales:**
  - `--syn-bg`, `--syn-card`, `--syn-card-2` (superficies);
  - `--syn-well` (pozos de lecturas y pistas);
  - `--syn-edge`, `--syn-edge-hi` (bordes);
  - `--syn-text`, `--syn-muted`, `--syn-accent` (texto y acento);
  - `--syn-track` (pista del arco).
  - Se derivan de los tokens del tema, así que Stage y Studio Dark funcionan sin duplicar reglas.
- **Color por etapa (`--stage`):**
  - fuente `#ffb02e`, filtro cian, amplificador `#4fe3a1`, modulación / LFO / macros `#b07cff`;
  - GLOBAL, barra de patch y deck usan el acento cian.
  - El arco del knob, el relleno del fader, la gráfica de envolvente y el segmentado activo toman `--stage`.
- **Knob SYNTH:**
  - pista y arco de valor en el radio 33, de 5 de grosor;
  - modulación en el radio 38,6, de 3 de grosor;
  - tapa plana y puntero;
  - sin aros de LED ni texturas.
- **Global frente a capa:** lo que afecta a A–D vive en la columna GLOBAL y en la barra de patch; todo lo demás es de la capa activa.

### Nota sobre container queries y zoom AUTO
- Con zoom AUTO el lienzo lógico de la consola mide entre 1280 y 1422 × 800 px CSS en cualquier ventana de 960×600 a 2560×1440 (`store/uiZoom.ts`). Medidas: 960×600 → 1280×800 (zoom 0,75); 1920×1080 → 1422×800 (zoom 1,35).
- En consecuencia:
  - las reglas `@container console (max-height: 820px)` se aplican siempre con AUTO;
  - las de `max-width` por debajo de 1280 solo con zoom manual.
- Para la ventana más pequeña conviene apuntar a `max-width: 1300px`.

## 7b2. SYNTH RACK (`styles/synth-rack.css`, v44)

- **Estructura (v47):** barra de patch; columna lateral `.srk-side` (capas A–D, COPY / PASTE, **GLOBAL · A–D** `.srk-global` en rejilla de 5 knobs pequeños, fuentes de modulación en rejilla de 3 columnas); 3 pestañas **FUENTE · FILTROS · AMP** · **EXPRESIÓN · MOD · SEQ** · **INSERTS / EQ** (4 con DX7 / MT-32 / D-50: + EDITOR); y la página activa. `LEGACY_PAGES` traduce las pestañas guardadas antiguas.
- **v48:** columna lateral de 212 px; `.srk-global` y `.mod-bar` crecen (`flex: 1 1 auto`) y reparten sus filas con `space-evenly`. FM · DX7 usa `.dx7-page`: rejilla de 24 columnas (voz / afinación / salida; global · PITCH EG · LFO; operadores en 3 columnas por tarjeta), con `display: contents` en los contenedores intermedios; por debajo de 1100 px se ocultan los textos auxiliares de los campos. D-50 = 4 pestañas (+ D-50 EDIT).
- **`.srk-sound`:** tres columnas `.srk-col` (`1.32fr 1fr .82fr`) con borde superior del color de la etapa, título y sub-pestañas propias (`.srk-col__tab`, LED `.srk-col__led` si la sección está en uso; recordadas en `liveStage.synth.col.<nombre>`). El cuerpo `.srk-col__body` es `flex: 1 1 0` y solo él se desplazaría si una pantalla muy pequeña no lo admitiera. Las pantallas (OSC, FILTER, gráfica AMP) se estiran y los controles mantienen su tamaño.
- **`.srk-motion`:** rejilla `"lfo lfo matrix" / "expr expr voice" / "seq seq seq"`; los pasos del SEQ ocupan dos filas (▲ valor ▼ / ACC SLD REST). La matriz parte sus filas en dos líneas en su columna estrecha.
- **Títulos dentro del recuadro:** `.group > legend` va en posición absoluta dentro del padding superior (21 px) con elipsis; ya no se dibuja sobre el borde.
- **D-50 EDIT (`.d50e`):** tira de patch con columnas `auto-fill` de 54 px, selector de tono / parcial y cinco bloques en columnas (TONO, LFO · EQ · CHORUS, WG, TVF, TVA) con campos numéricos, sin knobs, para que quepa el patch entero.
- **Sin scroll:** cada página es una rejilla que reparte el alto disponible. Las pantallas (OSC, FILTER, LFO, envolventes) se estiran y los controles quedan con su tamaño. Los contenedores flexibles usan `flex: 1 1 0` y filas `minmax(0, 1fr)` para que la altura sea definida (con `auto`, las filas «auto» se estiran).
- **Escala propia del SYNTH:** se fija con tokens locales (`--knob-sm: 30px`, `--ctl-h: 24px`) y tamaños de letra. El aspecto (colores, bordes, LED) sigue viniendo de `controls.css`.
- `layout-audit.mjs` comprueba en cada página del SYNTH que `scrollHeight ≤ clientHeight`.
- v55: el layout antiguo `.view--synth-studio` se eliminó de `studio-redesign.css`; el archivo solo conserva la paleta `--studio-*`, retoques del shell y `.studio-tab__icon`.

## 7c. Controles unificados (`styles/controls.css`, v43)

Una sola definición visual para knobs, botones (`.btn`, `.hwbtn`, `.icon-btn`), interruptores LED, segmentados, pestañas, campos, faders, sliders (`input[type=range]`), pads de programa, rocker de transposición y el clúster de cabecera (tempo, PANIC).

- Tokens: `--ctl-bg`, `--ctl-raised`, `--ctl-hover`, `--ctl-edge`, `--ctl-edge-hi`, `--ctl-text`, `--ctl-muted`, `--ctl-accent`, `--ctl-track`, `--ctl-led-off`, `--ctl-radius` (4 px), `--ctl-h` (28 px) y `--ctl-on` (= `--stage` → `--section-accent` → acento).
- Las texturas de aluminio se anulan en los tokens (`--alu-*: none`): todos los paneles quedan planos.
- Especificidad: `.console :is(.btn.hwbtn, .view--main .btn.hwbtn)` iguala el peso de `stage-buttons.css` y gana por orden. Sin `!important`.
- Una vista no redefine el aspecto de un control: solo su tamaño (las alturas y tipografía del SYNTH viven en `synth-rack.css`).

## 7d. Acabado de instrumento (`styles/instrument-v49.css`, v49)

Sustituye el acabado plano de 7c (que seguía siendo la base de geometría) por uno propio. Se carga la última; solo presentación.

- **Knob** (`ui/Knob.tsx`): arco de valor (r 34) con halo (`.knob__halo`, 17 % de opacidad), escala impresa de 11 marcas (`.knob__scale`; extremos y centro más largos), cuerpo con bisel iluminado arriba (`#knob-body`, `#knob-edge`), moleteado de 32 líneas, cara (`#knob-face`) e indicador corto sobre la cara (r 9 → 19,5). Etiqueta y lectura centradas bajo el eje.
- **Fader** (`.fader--ladder`): ranura de 4 px hundida, escala de 8 divisiones a ambos lados, relleno de valor fino con brillo y tapa de consola de 14 px con línea índice blanca. Los faders de envolvente del SYNTH usan el mismo acabado.
- **Teclas** (`.btn`, `.hwbtn`, `.icon-btn`, pestañas, segmentados, interruptores): relieve (`--key-top` → `--key-bot`, luz interior arriba, sombra abajo); pulsada = hundida; encendida = color de la sección (`--ctl-on`) en el relieve. LED en forma de píldora (10 × 4 px). Los diálogos (portal, fuera de `.console`) usan la misma tecla.
- **Teclas de programa** (`.pad`): relieve con tira de luz superior de 3 px: color de la sección (activa), ámbar (guardar) o cian (cargando).
- **Centrado:** en PIANO, ORGAN, FX y PERFORM la última fila de knobs de un recuadro queda centrada; en SYNTH · AMPLIFICADOR faders y knobs forman un bloque centrado (knobs en una fila bajo los faders, separados por una línea).

## 7e. Frontal de hardware (`styles/hardware-v50.css`, v50)

Se carga después de 7d y cambia el lenguaje a «sintetizador real»:

- **Knob = encoder:** anillo `.knob__segs` de 21 segmentos (`.knob__seg.is-lit` en `--ctl-on`), falda `#knob-body` moleteada, tapa `.knob__metal` (`#knob-metal`, aluminio claro) y muesca `.knob__notch`. El arco, el halo, la escala y el puntero de 7d quedan ocultos. Fuera de `.console` el anillo y la tapa no se dibujan.
- **Teclas de goma:** `--key-*` en gris neutro; encendida = retroiluminación radial en `--backlit` (= `--ctl-on`) con brillo exterior. Las pestañas conservan la barra inferior de página.
- **Pulsador de programa:** `.pad` es una bahía hundida con rejilla `[pulsador 44 px][tira de nombre]`; `.pad__number` es el pulsador (retroiluminado en `.is-active`, ámbar en STORE, cian al cargar) y `.pad__name > .pad__text` la tira LCD (2 líneas).
- **Paneles:** `.panel--section` con luz superior y sombra inferior; títulos y leyendas con `letter-spacing: .12em`.

## 7f. Editor moderno y acento azul (`styles/pigments-v51.css`, v51)

- **Acento:** `--ctl-accent: #3d9bff`, `--studio-accent: #4aa3ff`; en `theme.css` el chasis STAGE es azul (`--chassis #1b4380`) y `--led`, `--select-*`, `--red*` son azules. Rojo solo para peligro y clip.
- **Knob:** sin anillo de LEDs (7e); `.knob__track` (r 34, 2,6) + `.knob__arc` (3) separados de la tapa; sombra `.knob__skirt` (r 27,5 vía CSS `r`); tapa oscura `.knob__cap` (r 25) por defecto y tapa clara `.knob__metal` en `.knobs > .knob:first-child` y `.head-vol .knob`.
- **Lecturas:** `.knob__value` en chip redondeado (radio 9 px) con el valor tintado del color de sección.
- **Pestañas:** `.tabs__tab` / `.srk-tab` planas con barra superior de 2 px (activa = color de sección).
- **Programa:** tesela `.pad` plana; `.pad__number` pequeño arriba, `.pad__name > .pad__text` (2 líneas) y barra inferior `::after` que se enciende.
- **Tempo:** `.tempo` = `.tempo__step` (−) · `.tempo__lcd` (`.tempo__head` con `.tempo__beat` que late a `--beat` = 60/BPM s, `.tempo__src` INT/EXT; `.tempo__readout`) · `.tempo__step` (+) · `.tempo__keys` (TAP, EXT).
- **Medidores:** todos en escala fija de dBFS (−48…+6); el degradado pertenece a la escala, nunca a la parte encendida.

### 7g. Drawbars (v53)

- Ranura: surco de 4 px dibujado con `.fader__track::before`; la pista conserva 20 px (16 px en PERFORM) como área táctil.
- Varilla cromada de 4 px; tapa *tip* de altura `--db-cap` (30 px / 20 px), sin borde, con brillo lateral (`::before`) y línea grabada (`::after`).
- Escala 0-8: 7.5 px mono, activos `#ffffff8c`, nivel actual en `--ctl-accent`.
- Cambiar la altura de la tapa solo con `--db-cap`: la posición en `FaderView` depende de ella.

### 7h. Buscador y editores escalables (v54)

- **Buscador**: rejilla `head / quick / nav list insp / foot` (228px | 1fr | 300px), compacta con container queries a 1280 y 1080. Las filas usan `--sb-row-cols`. El inspector abre con un LCD (origen·número, categoría, nombre) y termina en `.sb__actions` fijo (◀ CARGAR ▶, azul de acento). Las categorías toman su tono de `catStyle`; no añadir colores sueltos.
- **Editores DX7/D-50**: la página es contenedor `srk-editor` (`container-type: size`) y los tamaños salen de `--ed-field`, `--ed-input`, `--ed-label`, `--ed-gap` en `cqh` con `clamp()`. El DX7 usa una escala menor (6 operadores) y una regla `max-aspect-ratio: 1.76` para pantallas 16:10. Los `select` de enumeraciones se quedan en 10px para no cortar texto.

### 7i. Pantallas unificadas (`styles/lcd-v55.css`, v55)

- Todas las pantallas comparten el mismo panel oscuro con matices verde oscuro y trazo verde claro: `.lcd` (programa, patch, banco, DX7), `.synth-screen` (osciloscopio, filtro, LFO), `.env-graph`, `.eq-screen`, `.tempo__lcd` y `.sb__lcd` del buscador. Se carga la última.
- Los colores salen de `--lcd-back-hi/--lcd-back/--lcd-back-lo` (cristal) y `--lcd-ink/--lcd-ink-2/--lcd-ink-dim/--lcd-ink-faint/--lcd-fill` (tinta). Dentro del panel se redefinen `--oled-*`, `--stage` y `--eq-*`, así las gráficas existentes (SVG y canvas) toman la tinta sin tocar sus componentes. Para otro color de pantalla se cambian solo esas variables.
- Las gráficas son vectoriales: trazo verde claro con un brillo suave (`--lcd-shadow`, `--lcd-glow`). PERFORM conserva su alfabeto de píxeles (`PixelText`).
- Una pantalla apagada (`.synth-screen.is-off`) se atenúa con un filtro (gris oscuro), no con opacidad.
- Nombres de programa/patch: `ui/FitText.tsx` reduce la letra (hasta 60 %, 70 % en los pads de PERFORM, que admiten 2 líneas) antes de recurrir a "…". `PixelText` ya escala su SVG al ancho disponible.

### 7j. Estilo de interfaz: MODERNO / VINTAGE (`styles/vintage/`, v56–v57)

- Es independiente del tema. El tema decide el color (STAGE rojo, STUDIO DARK azul); el estilo decide la forma de los controles.
- Cada parte tiene su atributo en `<html>`: `data-ui-surfaces|knobs|faders|buttons|displays|meters|keyboard` = `modern` | `vintage`. Toda regla vintage empieza por `[data-ui-PARTE="vintage"] .console …`, así las partes se combinan libremente. Una regla nueva de un control debe seguir ese patrón si cambia su forma en VINTAGE.
- Archivos (solo VINTAGE, se cargan los últimos): `styles/vintage/vintage-base.css` (forma de cada parte) y `styles/vintage/vintage-palette.css` (paleta propia). Las reglas que valen para los dos estilos no van ahí (p. ej. bancos de programas: `styles/programs-v56.css`).
- Colores vintage: `--vt-strip-a/b` (franjas: rojas en STAGE, azul pizarra en STUDIO DARK), `--vt-lamp*` (lámpara de las teclas: VERDE en STAGE, ÁMBAR en STUDIO DARK; usar siempre estos tokens, nunca el hex), `--vt-lamp-*` (lámpara ámbar), `--vt-ivory`, `--vt-ink`.
- Paleta vintage (v57–v58): **sin azules en botones**. Con BOTONES · LEDS vintage, los acentos (`--led`, `--accent-*`, `--ctl-accent`, `--studio-accent`…) pasan a verde en STAGE y a ámbar en STUDIO DARK; en ambos temas las superficies de control (`--ctl-*`, `--studio-deep/raised/line`), `--cyan`, `--section-accent` y `--focus-ring` dejan el gris azulado. Fondos y ambientación siguen al tema (STAGE rojo, STUDIO DARK azul pizarra). MODERNO no cambia.
- Barra superior: cada `.instnav__link[data-section]` lleva su color en `--nav-c`. MODERNO en `styles/nav-colors-v58.css` (PERFORM = `--led`, PIANO ámbar, SYNTH cian, ORGAN violeta); VINTAGE en `vintage-palette.css` (PERFORM = `--vt-lamp`, PIANO marfil, SYNTH la otra lámpara, ORGAN rojo).
- TRANSPOSE / OCTAVE SHIFT (`.stepper`) **no cambian en VINTAGE**: muestran el número normal (sin 7 segmentos) y `vintage-palette.css` les devuelve las variables del tema guardadas en `:root` como `--vt-keep-*`.
- Knobs vintage: mismo SVG; se ocultan arco y anillos, se muestran `knob__scale`, `knob__rim`, `knob__grip` y la tapa `#knob-v-face`; los arcos de modulación se conservan. `.knob--lg` y `.head-vol` usan el encoder metálico (`#knob-v-metal`).
- `SevenSeg` (solo el número de programa del LCD de PERFORM) pinta las dos formas (texto y segmentos) y el CSS muestra una según `data-ui-displays`; el texto queda como nombre accesible.
- Acento de tema: `--accent-ui`, `--accent-soft-ui`, `--accent-rgb` (para `rgb(var(--accent-rgb) / α)`). No volver a escribir azules o rojos fijos en los controles.

## 8. Pendiente de consolidar

- La apariencia de los controles ya vive solo en `controls.css`, pero las reglas antiguas (`pro-console`, `stage-buttons`, `perform-polish`, `hardware-finish`) siguen cargándose debajo.
  - Objetivo: borrar esas reglas de apariencia y dejar en ellas solo la geometría.
- Unificar todos los diálogos: cabecera, pie de botones y scroll interno.
- Unificar visualmente los ecualizadores (EQ del rack, EQ de capa del synth y Sound EQ del piano).
- Revisar los breakpoints `max-height: 820px` heredados: con zoom AUTO siempre están activos (ver 7b).
