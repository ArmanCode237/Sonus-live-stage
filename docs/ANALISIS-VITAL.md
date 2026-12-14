# Análisis de Vital y comparación con el SYNTH de Live Stage

Referencia: `improveRef/vital-main` (Vital, de Matt Tytel, GPL-3.0). Live Stage es AGPL-3.0, que es compatible con GPL-3.0.

Restricciones de la licencia y del autor:

- No se pueden usar los nombres "Vital", "Vital Audio", "Tytel" ni "Matt Tytel" para promocionar o nombrar un producto.
- Los presets gratuitos de Vital no se pueden redistribuir.
- Este documento describe algoritmos; si se reimplementa alguno, se acredita a Vital en `CREDITS`.

Rutas citadas, relativas a `improveRef/vital-main/src`:

- `synthesis/producers/synth_oscillator.*` — el oscilador.
- `synthesis/lookups/wavetable.h`, `common/wavetable/*` — la tabla y su creador.
- `synthesis/modulators/*`, `synthesis/modules/modulation_connection_processor.cpp` — modulación.
- `common/synth_parameters.cpp`, `synthesis/framework/synth_module.cpp` — parámetros y escalas.
- `interface/editor_sections/*`, `interface/editor_components/*` — interfaz.

---

## 1. Arquitectura general

| Bloque | Vital |
|---|---|
| Osciladores | 3 osciladores wavetable más 1 sampler (SMP) |
| Filtros | 2 filtros por voz más un filtro de efectos (Filter FX) |
| Envolventes | 6 (DAHDSR con curva por etapa); ENV 1 es fija al amplificador |
| LFO | 8 LFO dibujables (hasta 100 puntos con curva por segmento) |
| Random | 4 generadores aleatorios |
| Macros | 4, con nombre editable |
| Otras fuentes | NOTE, VELOCITY, LIFT, AFTERTOUCH, SLIDE, STEREO, RANDOM, PITCH WHEEL, MOD WHEEL, NOTE IN OCTAVE (MPE completo) |
| Conexiones | hasta 64 conexiones de modulación |
| Polifonía | hasta 32 voces |
| Unison | hasta 16 por oscilador, dentro del oscilador |

Cada oscilador elige su **destino**: FILTRO 1, FILTRO 2, los dos, directo a efectos o salida directa.

---

## 2. Wavetables

### 2.1 Cómo se guarda una tabla

- Cada **frame** tiene **2048 muestras** (`kWaveformBits = 11`).
- Una tabla tiene hasta **257 frames** (`kNumOscillatorWaveFrames`). El knob **WAVE FRAME** va de 0 a 256.
- Por cada frame se guardan:
  - la forma en el tiempo (`wave_data`);
  - el **espectro**: amplitudes (`frequency_amplitudes`), espectro normalizado y fases.
- **No usa mip-maps.** El oscilador reconstruye la forma de onda a partir del espectro cada vez que la necesita (ver 2.3).

### 2.2 Cómo se crea una tabla: keyframes y morph de creación

Una tabla no es una lista fija de frames. La define el **WavetableCreator** (`common/wavetable/wavetable_creator.cpp`):

- **Grupos** de componentes. Si hay varios grupos, sus resultados se suman y se promedian.
- Cada grupo tiene **fuentes**:
  - Wave Source: una forma dibujada o pegada;
  - Line Source: una forma de puntos;
  - File Source: audio importado, con varios modos de corte;
  - Shepard Tone.
- Cada grupo tiene también **modificadores**: Phase, Wave Window, Frequency Filter, Slew Limiter, Wave Fold y Wave Warp.
- Cada componente tiene **keyframes** en posiciones 0–256. Entre dos keyframes, los frames se **interpolan al construir la tabla**:
  - estilo de interpolación: **None**, **Linear** o **Cubic** (Catmull-Rom con los vecinos);
  - modo de interpolación de la fuente: **Time** (mezcla de muestras) o **Frequency** (mezcla de amplitudes y fases del espectro, sin cancelaciones de fase).
- `render()` genera los 257 frames uno por uno. Después normaliza y quita la DC opcionalmente.

**Consecuencia:** el "morph" suave de Vital ocurre al **crear** la tabla. En tiempo real el oscilador solo lee el frame entero más cercano (`toInt(frame)`, `synth_oscillator.cpp:813`).

### 2.3 Cómo suena una tabla en tiempo real

`SynthOscillator::processOscillators` (`synth_oscillator.cpp:1356`) hace esto por voz:

1. Cada **7 ms** (`kWavetableFadeTime = 0.007`) construye un **búfer nuevo** de un ciclo:
   - toma el espectro del frame actual (incluida su modulación);
   - aplica el **morph espectral** elegido (2.4);
   - **corta los armónicos** que pasarían de Nyquist para la nota actual (`last_harmonic`, a partir del incremento de fase);
   - hace la FFT inversa.
2. Durante los siguientes 7 ms **mezcla linealmente** el búfer anterior con el nuevo (`from_buffers` → `to_buffers`, con `t` de 0 a 1).
3. Lee el búfer con interpolación lineal.

Así consigue tres cosas a la vez:

- banda limitada exacta para cualquier nota, sin mip-maps ni aliasing;
- cambios de frame y de morph sin clics (crossfade de 7 ms);
- morph espectral modulable por voz, a costa de una FFT inversa por voz cada 7 ms.

### 2.4 Morph espectral (SPECTRAL MORPH, 12 tipos)

Se aplica sobre el espectro del frame, con **AMOUNT** de 0 a 1 (`spectral_morph.h`):

| Tipo | Qué hace |
|---|---|
| VOCODE | desplaza los formantes del espectro (factor hasta ×2), manteniendo la afinación |
| FORM SCALE | igual que VOCODE pero sin compensar la frecuencia de la nota |
| HARMONIC SCALE | estira los armónicos (×1 a ×4): suena más brillante y metálico |
| INHARMONIC SCALE | estiramiento no armónico (hasta ×12): campanas |
| SMEAR | difumina las amplitudes hacia los armónicos vecinos |
| RANDOM AMPLITUDES | multiplica cada armónico por un valor aleatorio fijo (16 etapas) |
| LOW PASS / HIGH PASS | corta armónicos de forma perfecta (filtro "brick-wall" espectral) |
| PHASE DISPERSE | gira la fase de cada armónico de forma cuadrática: suena hueco y "láser" |
| SHEPARD TONE | mezcla con la octava de arriba (ilusión de subida infinita) |
| SKEW | lee cada banda de frecuencia en otro frame de la tabla |

### 2.5 Distorsión de fase (DISTORTION, 13 tipos)

Se aplica a la fase **al leer** el búfer:

- **SYNC** (hasta ×16) y **FORMANT** (sync con ventana de medio seno);
- **QUANTIZE**, **BEND**, **SQUEEZE** y **PULSE WIDTH** (la fase va más rápido en una parte del ciclo);
- **FM** y **RM** desde el OSC A, el OSC B o el sampler.

Tienen **DISTORTION AMOUNT** y **DISTORTION PHASE**.

### 2.6 La pantalla de la wavetable (`interface/editor_components/wavetable_3d.cpp`)

- Se dibuja con OpenGL en **tres vistas**, que se alternan con un botón:
  - **3D:** todos los frames en perspectiva y en diagonal, con el frame actual resaltado en su posición;
  - **2D:** el ciclo actual relleno;
  - **ESPECTRO:** barras en dB, de −30 a +50 dB, con +3 dB por octava.
- Dibuja **lo que suena**: el frame, el morph y la distorsión **con la modulación aplicada** (`getOutputsTotal`), recalculados en el hilo de la interfaz.
- Dibuja **dos líneas**, izquierda y derecha, porque la modulación estéreo y el unison pueden diferir entre canales.
- **Arrastrar en vertical** sobre la pantalla mueve el WAVE FRAME. La rueda también lo mueve. Al pasar el ratón aparece el valor.
- Se puede **soltar un archivo de audio** encima para crear una tabla.
- Menú del botón derecho: guardar, copiar, pegar, inicializar, texto a wavetable y resintetizar el preset.
- Un clic en el lápiz abre el **editor de tablas** a pantalla completa (`WavetableEditSection`): lista de grupos y componentes, línea de tiempo de keyframes con su playhead, y el editor de cada componente.

---

## 3. Unison y voces

### 3.1 Unison dentro del oscilador

El unison **no gasta voces de polifonía**: cada oscilador calcula hasta **16 copias** dentro de la misma voz, que comparten filtro y envolventes.

| Parámetro | Qué hace (`synth_oscillator.cpp:610` y `716`) |
|---|---|
| VOICES (1–16) | número de copias |
| DETUNE | cantidad de desafinación; el knob es cuadrático (más fino cerca de 0) |
| DETUNE RANGE | rango máximo del detune (por defecto 2) |
| DETUNE POWER (−5…+5) | **curva del reparto**: con valores positivos las copias se agrupan cerca del centro y solo las extremas se abren; con negativos, al revés |
| BLEND | nivel de la copia central frente a las desafinadas: central de 1.0 a 0.4 y desafinadas de 0.6 a 0; después se normaliza la **potencia** (raíz de la suma de cuadrados) para que el volumen no cambie |
| STEREO SPREAD | reparte las copias en el estéreo con *equal-power* |
| STACK STYLE (11) | multiplica la afinación de cada par de copias: Normal, Center Drop Octave (½ y ¼), Octave, 2× Octave, Power Chord (dos variantes), Major Chord, Minor Chord, Harmonic Series y Odd Harmonic Series |
| FRAME SPREAD | cada copia lee otro frame de la tabla (la central en el frame del knob y las demás repartidas) |
| SPECTRAL MORPH SPREAD / DISTORTION SPREAD | cada copia con otra cantidad de morph o de distorsión |
| SPECTRAL UNISON | activa el cálculo espectral por copia (más CPU); si está apagado, todas las copias comparten búfer |
| RANDOM PHASE / PHASE | fase de inicio al azar por copia, o fija |

El reparto es simétrico: la mitad de las copias suben y la otra mitad bajan. La posición de cada par es `t = (2i + bump) / (N − 1)`, con `t' = powerScale(t, DETUNE POWER)` y `cents = t' × DETUNE × RANGE`.

### 3.2 Voces

| Parámetro | Valores |
|---|---|
| POLYPHONY | 1 a 32 |
| VOICE PRIORITY | Newest, Oldest, Highest, Lowest, Round Robin |
| VOICE OVERRIDE | Kill (corta la voz robada) o Steal (la reutiliza con su envolvente) |
| LEGATO | sí / no |
| PORTAMENTO | TIME (exponencial), SLOPE (curva del glide), FORCE (también sin legato) y SCALE (el tiempo depende del intervalo) |
| VELOCITY TRACK, PITCH BEND RANGE, MPE, OVERSAMPLING (×1…×8) | — |

---

## 4. Modulación: fuentes, conexiones y destinos

### 4.1 Las fuentes

| Fuente | Detalle (`synthesis/modulators`) |
|---|---|
| **ENVELOPE 1–6** | DELAY, ATTACK, HOLD, DECAY, SUSTAIN y RELEASE, con **ATTACK / DECAY / RELEASE POWER** (curva de −20 a +20 por etapa). Los tiempos usan un knob **cuártico** (valor⁴ segundos, hasta ~32 s): mucha resolución en tiempos cortos |
| **LFO 1–8** | **forma dibujada** (`LineGenerator`, hasta 100 puntos con *power* por segmento y opción SMOOTH), calculada en una tabla de 2048 puntos |
| **RANDOM 1–4** | estilos **Perlin** (ruido suave), **Sample & Hold**, **Sine Interpolate** y **Lorenz Attractor** (caótico); SYNC, STEREO y modo libre o reiniciado por nota |
| **MACRO 1–4** | knobs globales con nombre editable; cada uno es también una fuente que se arrastra |
| Teclado y MPE | NOTE, NOTE IN OCTAVE, VELOCITY, LIFT (velocidad de soltar), AFTERTOUCH, SLIDE, STEREO (−1 a la izquierda, +1 a la derecha), RANDOM (un valor nuevo por nota), PITCH WHEEL y MOD WHEEL |

**Modos de disparo del LFO (SYNC TYPE):**

- **TRIGGER:** reinicia en cada nota.
- **SYNC:** sigue el transporte.
- **ENVELOPE:** un solo ciclo.
- **SUSTAIN ENVELOPE:** se detiene en un punto hasta soltar la nota.
- **LOOP POINT:** repite desde un punto.
- **LOOP HOLD:** repite la parte sostenida.

**Más parámetros del LFO:**

- **Frecuencia:** en segundos, a tempo (normal, con puntillo o tresillo) o **KEYTRACK** (la frecuencia sigue la nota, con TRANSPOSE y TUNE: un LFO puede sonar como un oscilador).
- **FADE**, **DELAY**, **STEREO** (desfase entre canales) y **PHASE** (punto de inicio).
- **SMOOTH** con su tiempo, que suaviza la salida (*slew*).

**Polifonía de las fuentes:** cada envolvente, LFO y random existe **por voz** y también en una versión global. Si el destino es por voz (cutoff de un filtro, frame de un oscilador…), cada voz recibe su propio valor. Si el destino es global (un efecto, por ejemplo), se usa la versión monofónica.

### 4.2 La conexión de modulación

Cada conexión (`modulation_connection_processor.cpp`) tiene:

- **AMOUNT** de −1 a 1, como **fracción del rango del destino** (`destination_scale = rango del parámetro`);
- **BIPOLAR:** la fuente pasa de 0…1 a −0.5…+0.5;
- **STEREO:** el canal derecho recibe la cantidad invertida;
- **BYPASS:** la desactiva sin borrarla;
- **POWER / MORPH** (−10…+10): curva de la fuente, conservando el signo;
- **REMAP:** una curva dibujable (otro `LineGenerator`) que transforma la fuente antes de aplicar la cantidad, como en el editor de LFO.

Los cambios de cantidad se interpolan muestra a muestra (sin saltos).

### 4.3 Dónde se suma la modulación

En `SynthModule::createPolyModControl` (`synth_module.cpp:146`):

```
valor_final = escala( base + Σ (fuente_i × amount_i × rango) )
```

La suma se hace en el **espacio "crudo" del knob**, y la escala (cuadrática, cúbica, cuártica, exponencial…) se aplica **después**. Por eso una modulación se oye igual en todo el recorrido del knob. El cutoff, por ejemplo, está en semitonos (8–136), así que un LFO lo mueve las mismas octavas con el cutoff alto o bajo.

**Casi todos los parámetros** (cientos, contando cada oscilador, envolvente, LFO y efecto) son destinos, incluidos los de los efectos y los de las propias fuentes, como la frecuencia de un LFO o el ataque de una envolvente.

### 4.4 Cómo se conecta en la interfaz

- **Arrastrar y soltar** (`modulation_manager.cpp`):
  - cada fuente tiene un botón con un ícono que se arrastra;
  - al empezar a arrastrar, todos los destinos posibles se marcan;
  - al soltar sobre un knob se crea la conexión;
  - mientras se arrastra, la **rueda del ratón** ajusta la cantidad.
- **Cantidad inicial automática:** lo que le falta al knob para llegar al máximo; si la conexión es bipolar, el doble del margen al extremo más cercano.
- **Anillos en los knobs:** cada conexión dibuja un anillo de color alrededor del knob, con su rango.
- **Medidor en vivo:** cada knob modulado muestra el valor actual (`ModulationMeter`).
- Al pasar el ratón sobre una fuente aparecen sus **mini-knobs de cantidad** junto a cada destino; el botón derecho ofrece BIPOLAR, STEREO, BYPASS y quitar.
- **MATRIX:** tabla con SOURCE, BIPOLAR, STEREO, MORPH (power), AMOUNT y DESTINATION, más el editor **MOD REMAP** de la fila elegida (con presets de curva). Se puede ordenar y filtrar por categoría.

---

## 5. Interfaz gráfica

### 5.1 Estructura de la ventana (`full_interface.cpp`)

La ventana mide 1400 × 820 por defecto (mínimo 350 × 205) y escala todo de forma proporcional.

```
┌──────────────────────────── HEADER (48 px) ─────────────────────────────┐
│ logo · pestañas VOICE / EFFECTS / MATRIX / ADVANCED · preset · osciloscopio · volumen │
├────┬──────────────────────────────┬─────────────────────────────────────┤
│MAC │ OSC 1  (wavetable 3D + knobs) │ ENVELOPE 1–6 (pestañas + editor)    │
│RO  │ OSC 2                         │ LFO 1–8      (pestañas + editor)    │
│1–4 │ OSC 3                         │ RANDOM 1–4   │ NOTE VEL LIFT … MPE  │
│    │ SMP                           ├─────────────────────────────────────┤
│OTRAS│ FILTRO 1 · FILTRO 2          │ VOICE (polifonía…) │ PORTAMENTO     │
│FUENTES├─────────────────────────────┴─────────────────────────────────────┤
│BEND│                      TECLADO                                      │
└────┴────────────────────────────────────────────────────────────────────┘
```

- **Columna izquierda:** las 4 **macros** y las fuentes PITCH WHEEL y MOD WHEEL.
- **Centro:** las pestañas del header cambian este bloque:
  - VOICE: osciladores, sampler y filtros;
  - EFFECTS: la cadena de efectos, reordenable arrastrando;
  - MATRIX: la matriz de modulación;
  - ADVANCED: ajustes de oscilador y globales.
- **Derecha (siempre visible):** las fuentes de modulación. Las pestañas numeradas de cada fuente **son** los botones que se arrastran.
- **Abajo:** VOICE, PORTAMENTO, BEND y el teclado.
- Todo se dibuja con **OpenGL**: knobs, anillos, líneas, la pantalla 3D y el osciloscopio. Los colores y tamaños salen de un **skin** JSON (`default.vitalskin`).

### 5.2 Un oscilador en pantalla (`oscillator_section.cpp`)

- **Barra superior:** encendido, nombre de la tabla con flechas anterior / siguiente y navegador, lápiz (editor de tablas) y botón de vista 3D / 2D / espectro.
- **La pantalla de la wavetable** ocupa el centro; debajo está el knob **WAVE FRAME**.
- **Dos selectores con su knob:**
  - **SPECTRAL MORPH** (tipo y cantidad);
  - **DISTORTION** (tipo y cantidad).
- **Un visor de unison** (`UnisonViewer`) muestra la desafinación de las copias. Lo acompañan los knobs **UNISON VOICES**, **DETUNE**, **BLEND** y **STEREO SPREAD**.
- **Afinación:** TRANSPOSE (con cuantización a escala), TUNE, PHASE / RANDOM PHASE, LEVEL, PAN y destino.

### 5.3 Otras pantallas

- **Editor de LFO** (`line_editor.cpp`, `lfo_editor.cpp`):
  - puntos que se arrastran, con una curva por segmento (se arrastra el punto medio);
  - rejilla configurable (hasta 32 × 24) y **modo pintar** con patrones;
  - SMOOTH, voltear en horizontal o vertical, importar y exportar LFO, y un punto de inicio;
  - el **playhead de cada voz** se ve moviéndose sobre la forma.
- **Editor de envolvente** (`envelope_editor.cpp`): los puntos de cada etapa se arrastran (tiempo y nivel) y la curva de cada etapa se dobla arrastrando el tramo. También muestra la posición actual.
- **Respuesta del filtro** (`filter_response.cpp`): la curva real del filtro con el cutoff y la resonancia modulados. Se arrastra en X/Y para mover el cutoff y la resonancia.
- **Osciloscopio y espectrograma** en el header (`oscilloscope.cpp`).
- **Navegador de presets** (`preset_browser.cpp`): búsqueda, autor, estilo, favoritos y carpetas.
- **Popups:** selectores y valores con unidades al pasar el ratón.

---

## 6. Comparación con nuestro SYNTH (v38)

| Tema | Live Stage v38 | Vital | Diferencia importante |
|---|---|---|---|
| Lectura de la tabla | 1024 muestras, 10 mip-maps por frame, interpolación entre frames continua | 2048 muestras, reconstrucción espectral cada 7 ms con crossfade | Vital no tiene mip-maps y puede aplicar morph espectral por voz |
| Frames | hasta 64 | hasta 257, generados con keyframes (time / spectral, linear / cubic) | Vital interpola al **crear** la tabla; nosotros, al **leerla** |
| Morph | WT MORPH = posición o mezcla con la tabla siguiente | posición + 12 morph espectrales + 13 distorsiones de fase | no tenemos ningún morph espectral |
| Unison | hasta 8, **cada copia es una voz completa** (consume polifonía y filtro por copia); detune lineal; normalización según coherencia | hasta 16 **dentro del oscilador**; DETUNE POWER, BLEND, STACK STYLE, FRAME SPREAD | nuestro unison cuesta 8 voces por nota y no tiene curva, blend ni stack |
| Envolventes | AMP y FILTRO (+ modo DIGITAL con 3 formas) | 6 DAHDSR con curva continua por etapa | faltan DELAY / HOLD, curvas continuas y envolventes libres |
| LFO | 4, 8 formas fijas, deform, fase, unipolar | 8 dibujables, 6 modos de disparo, keytrack, smooth | faltan formas dibujables y los modos ENVELOPE / LOOP |
| Random | 1 fuente RANDOM | 4 con Perlin, S&H, seno y Lorenz | — |
| Modulación por voz | las fuentes por voz solo llegan a **cutoff, nivel, pan y pitch**; las globales llegan a todo, pero **una vez por bloque y para todas las voces** | todas las fuentes, por voz, a todos los destinos por voz | es la diferencia de fondo más grande |
| Conexiones | 32, con amount, bipolar y 4 curvas | 64, con amount, bipolar, stereo, bypass, power continuo y remap dibujable | — |
| Pantalla de onda | v39: 2D / 3D / espectro con morph y distorsión, arrastrar para mover la posición | 3D / 2D / espectro, valor modulado, arrastrar para mover el frame | falta el valor modulado |

Lo que ya hacemos igual que Vital:

- el arrastrar y soltar de fuentes sobre los knobs, con anillos (v32.3);
- la cantidad expresada en el rango del destino;
- la base del knob nunca se sobrescribe.

---

### 6.1 Rendimiento de la lectura de wavetable (medido en v39)

Medido con `build-tests/LiveStageSynthBench` (2 capas WAVETABLE, acordes, sin efectos, 48 kHz, un núcleo):

| Caso | Lectura por copia (v37–v39 inicial) | Ciclo por voz (v39) |
|---|---|---|
| 2 capas × 4 notas × 8 copias | 38.5 % | 6 % |
| 2 capas × 6 notas × 8 copias | 57 % | 8.5 % |
| 2 capas × 6 notas × 16 copias | 108 % | 13 % |
| 2 capas × 6 notas × 8 copias, FRAMES 0.3 | 55 % | 9 % |
| ídem, posición moviéndose sin parar | — | 10–11 % |
| ídem, morph espectral moviéndose sin parar | 19 % (v39 inicial) | 12 % |
| ídem, distorsión BEND | 24 % | 15 % |

- **Por qué era caro:** cada copia del unison, en cada paso del oscilador (2 por muestra), elegía el mip-map con un `log2` y mezclaba 2 niveles × 2 frames (8 lecturas). El coste crecía con el número de copias.
- **Cómo lo hace Vital:** prepara un búfer por voz (y par de copias) con la forma ya limitada en armónicos para su nota y con el morph aplicado, y las copias solo interpolan ese búfer (con SIMD de 4 valores). Las copias casi no cuestan.
- **Qué hacemos ahora:** lo mismo. Cada voz mezcla una vez el frame y el mip-map de su nota (o aplica el morph espectral con IFFT) en un ciclo de 1024 muestras, solo cuando cambian la posición, la tabla, el morph o el tono, con un fundido de 5 ms. Cada copia lee ese ciclo con una interpolación lineal. El sonido es el mismo (test `tests/v39_wt_spectral.cpp`, sección 2b).
- **Diferencias que quedan:** Vital procesa 2 voces a la vez con SIMD y no sobremuestrea por defecto; nosotros calculamos el oscilador a doble frecuencia (sin aliasing) con un decimador polifase de 16 productos. Con FRAMES > 0 cada copia tiene su propio ciclo, en una memoria (~4 MB por capa) que solo existe mientras una capa encendida lo usa.
- **Otros ajustes:** la reconstrucción de un ciclo cuesta 4–7 µs (los morphs INHARM SCALE, PHASE DISP y SHEPARD usan aproximaciones polinómicas en vez de libm); las distorsiones de fase usan aritmética float sin llamadas a libm.

## 7. Qué conviene adoptar (por orden de impacto)

1. **Unison dentro del oscilador** (impacto alto, esfuerzo medio). **Hecho en v39** (SUSTRACTIVA y WAVETABLE; test `tests/v39_unison.cpp`).
   - Calcular las N copias en la misma voz: una fase y un incremento por copia, una sola cadena de filtro y envolventes.
   - Libera polifonía (hoy 8 copias × 8 notas = 64 voces) y permite 16 copias.
   - Añadir **DETUNE POWER**, **BLEND** con normalización de potencia y **STACK STYLE** (octavas, quinta, acordes, serie armónica).
   - Si el oscilador es wavetable, añadir **FRAME SPREAD**.
2. **Modulación por voz de todas las fuentes** (impacto alto, esfuerzo alto). **Hecho en v39**: 31 destinos por voz, VOICE LFO y VOICE RAND (test `tests/v39_voice_mod.cpp`).
   - Que VELOCITY, KEY, las envolventes y un LFO por voz lleguen a cualquier destino por voz (frame, morph, P1–P3 de OSC B/C, resonancia, drive, ring…), no solo a 4.
   - Mantener la suma en el espacio del knob antes de la curva, como ya hacemos.
3. **Morph espectral en la wavetable** (impacto alto, esfuerzo medio-alto). **Hecho en v39**: los 11 morphs espectrales (ciclo reconstruido por voz con IFFT real, fundido de 5 ms) y 6 distorsiones de fase (SYNC, FORMANT, QUANTIZE, BEND, SQUEEZE, PULSE), con sus AMOUNT modulables por voz (`src/modules/SynthWtSpectral.h`, test `tests/v39_wt_spectral.cpp`).
   - Ya tenemos FFT para los mip-maps. Se puede reconstruir el ciclo por voz cada ~5–10 ms con crossfade (el método de Vital), o empezar con morphs baratos sobre los mip-maps: LOW PASS / HIGH PASS espectral y HARMONIC SCALE.
   - Añadir 2–3 **distorsiones de fase** a la lectura de la tabla: SYNC, BEND y SQUEEZE (baratas, sin FFT).
4. **Pantalla de wavetable con 3 vistas** (impacto medio, esfuerzo bajo-medio). **Hecho en v39**: 2D / 3D / ESPECTRO en SVG (`webui/src/views/synth/SynthScreens.tsx`); el motor calcula el ciclo con morph y distorsión, los armónicos 1–64 y 24 ciclos a lo largo de la tabla (`GET /api/synth/wavetables/preview`, ~3–6 ms); arrastrar en vertical mueve la POSICIÓN.
   - **2D** (la actual), **3D** (todos los frames en perspectiva con el actual resaltado) y **ESPECTRO** (barras en dB).
   - Dibujar el valor **modulado** y permitir **arrastrar en vertical** para mover el frame. *Pendiente: el valor modulado (la webui no recibe la modulación por voz).*
   - Se puede hacer en SVG o Canvas en la webui, sin OpenGL.
5. **Envolventes DAHDSR con curva** y **LFO dibujables** (impacto medio, esfuerzo medio).
   - **DAHDSR:** DELAY y HOLD, y una curva continua por etapa en lugar de las 3 formas fijas.
   - **LFO dibujables:** puntos con *power* por segmento, renderizados a una tabla de 2048 valores.
   - **Modos de disparo del LFO:** ENVELOPE (un ciclo), LOOP y KEYTRACK.
6. **Conexiones más completas** (impacto medio, esfuerzo bajo).
   - **BYPASS** y **STEREO** en cada conexión.
   - **POWER** continuo en lugar de las 4 curvas, y más tarde un **REMAP** dibujable.
   - Subir a 64 conexiones y mostrar un **medidor en vivo** en cada knob modulado.
7. **Keyframes al importar** (impacto bajo, esfuerzo medio).
   - Al importar tablas de pocos frames, interpolar en modo **espectral** para generar los intermedios: transiciones sin cancelaciones de fase.

---

## 8. Estructura de ventanas e interfaz: qué rescatar sin copiar (v40)

Esta sección mira **cómo está organizada** la interfaz de Vital (ventanas, capas, interacción), no cómo se ve. La idea es tomar patrones de organización y de uso, y dibujarlos con nuestra propia identidad (rack de hardware, temas STAGE / STUDIO, tipografía y colores propios).

### 8.1 Cómo está armada la interfaz de Vital

**Un árbol de secciones** (`editor_sections/synth_section.h`):

- Toda la interfaz es un árbol de `SynthSection`. Cada sección tiene sus subsecciones, knobs, botones y componentes OpenGL, y sabe dibujar su fondo, su borde y su título.
- Las operaciones globales recorren el árbol: `setAllValues` (cargar un preset), `setActive`, `animate`, `reset`, `setSkinValues`.
- Una sección puede tener un **activador** (`setActivator`): un botón de encendido. Al apagarlo, una capa semitransparente (`OffOverlay`) cubre la sección, que sigue visible y editable pero atenuada.

**Una sola ventana con capas encima** (`full_interface.cpp`):

- El header tiene 4 pestañas (VOICE / EFFECTS / MATRIX / ADVANCED) que solo cambian el bloque central. Las fuentes de modulación, las macros y el teclado quedan siempre visibles.
- **Pestaña temporal:** el navegador de presets y el exportador de bancos ocupan el bloque central y el header muestra «PRESET BROWSER» en lugar de las pestañas. Al cerrarlo se vuelve a la pestaña donde estabas (`setTemporaryTab`, `clearTemporaryTab`).
- **Popups compartidos:** la ventana tiene un único juego de popups encima de todo:
  - `PopupBrowser`: un navegador de archivos que se abre junto al control que lo pidió (tablas, LFOs, samples);
  - `SinglePopupSelector` y `DualPopupSelector`: listas, la doble con categoría y elemento;
  - dos `PopupDisplay`: la burbuja con el valor y la unidad.

  Cualquier sección los pide al árbol (`showPopupSelector`, `showPopupDisplay`); ninguna crea los suyos.
- **Escalado:**
  - todo se dimensiona como fracción de 1400 × 820 (`setSizeRatio`);
  - si la ventana no tiene esa proporción, se usa la menor de las dos razones y sobra margen;
  - el redibujado continuo se puede apagar (`animate(false)`), lo que detiene osciloscopios y medidores.

**Pantalla de efectos** (`effects_interface.cpp`, `drag_drop_effect_order.cpp`):

- **Columna izquierda (20 % del ancho):** la lista de los 9 efectos, cada uno con su botón de encendido; se reordena arrastrando.
- **Derecha:** solo los efectos **encendidos**, apilados en ese orden en un área con scroll.
- Al encender un efecto en la lista aparece su panel; al apagarlo desaparece. Nunca se ven paneles vacíos.

**Interacción de cada knob** (`synth_slider.cpp`):

- doble clic vuelve al valor por defecto;
- la rueda del ratón ajusta el valor;
- un campo de texto numérico permite escribir el valor;
- la burbuja de valor aparece al pasar el ratón (opcional).
- El **clic derecho** abre un menú común a todos los knobs: «Set to Default Value», «Learn MIDI Assignment» / quitarla, «Enter Value», la lista de modulaciones conectadas y «Disconnect all modulations».

**Skin** (`look_and_feel/skin.h`):

- Unos 100 valores con nombre (`ValueId`: padding, alto de etiqueta, redondeo, tamaño de fuente…) y unos 120 colores (`ColorId`).
- 30 **overrides por sección** (`SectionOverride`: header, oscilador, filtro, LFO, cada efecto, navegador…): cada sección puede redefinir cualquier valor solo para ella.
- Todo se carga desde un JSON y se puede editar en vivo.

### 8.2 Lo que ya tenemos equivalente

| Patrón de Vital | En Live Stage |
|---|---|
| Doble clic = valor por defecto, rueda, ajuste fino | `ui/Knob.tsx`: doble clic, rueda, SHIFT fino, flechas del teclado |
| Escribir el valor | `ui/ValueReadout.tsx`: clic en el valor abre un campo con validación |
| Arrastrar fuentes de modulación sobre los knobs, con anillos | v32.3 (sección 4.4) |
| Sección apagada atenuada | parcial: `.osc-slot.is-off`, `.filter2.is-off`, `.shaper.is-off` (opacidad .62, se ilumina al enfocar) |
| Tema y tokens | variables CSS por tema (STAGE / STUDIO) en `styles/theme.css` |
| Pestañas que cambian solo el bloque central | barra lateral EDITOR / KEYZONES / FX RACK de cada módulo (v39) |

### 8.3 Qué conviene rescatar (por orden de utilidad)

1. **Menú contextual único para todos los controles** (impacto alto, esfuerzo bajo). **Hecho en v40:**
   - el menú de mapeo que ya abría el clic derecho (`ui/MappingLayer.tsx`) suma las secciones **VALOR** (escribir, POR DEFECTO, COPIAR / PEGAR) y **MODULACIÓN** (conexiones con su cantidad; quitar una o todas);
   - *pendiente:* POR DEFECTO usa el mínimo del rango (o 0 / ×1), igual que el doble clic, porque el catálogo del motor (`ParameterRegistry`) no publica valores por defecto.
   - Clic derecho (o pulsación larga en pantalla táctil) sobre cualquier knob o fader: VALOR POR DEFECTO, ESCRIBIR VALOR, APRENDER MIDI / QUITAR MIDI, la lista de modulaciones que llegan a ese knob con su cantidad y QUITAR MODULACIONES, COPIAR / PEGAR VALOR.
   - Hoy cada función está en un sitio distinto: el doble clic, el lector de valor, el modo MAP y la matriz.
   - Un solo componente en `ui/` que abre `Knob` y `ParamFader`, dibujado con nuestro estilo de menú.
2. **Ver solo los efectos activos** (impacto alto en espacio, esfuerzo medio). **Hecho en v40:**
   - una barra **CADENA** (IN → EQ → 1…5 → OUT) en FX RACK; se reordena arrastrando o con Alt + ← / →;
   - los slots vacíos se encogen a una columna estrecha.
   - En FX RACK, una **lista de cadena** compacta con los 5 slots (nombre, encendido, envíos totales) que se reordena arrastrando, en lugar de las flechas ◀ ▶.
   - El área grande muestra solo los slots ocupados, con más espacio para sus controles. Lo mismo para INSERTS de cada capa.
3. **Popups compartidos en lugar de modales por pantalla** (impacto medio, esfuerzo medio). **Pospuesto:**
   - el menú del control ya es único;
   - los selectores siguen siendo `<select>` nativos (accesibles y ligeros); conviene cambiarlos solo cuando haga falta una lista con categorías.
   - Un único `PopupHost` en la raíz de la app con 3 servicios: `selector` (lista, o lista doble categoría → elemento), `browser` (lista de archivos junto al control) y `bubble` (valor y unidad).
   - Lo usarían el selector de tabla del WAVETABLE, el selector de cartucho / voz del DX7, el tipo de efecto de cada slot y el selector de sonido de cada capa del piano.
   - Ventajas: una sola implementación de teclado, foco y ESC, y menos DOM por pantalla.
4. **Pestaña temporal para la LIBRERÍA** (impacto medio, esfuerzo bajo). **Hecho en v40:** el botón **LIBRERÍA** de la barra lateral abre el buscador del módulo dentro de la vista (`SoundBrowser inline`); ESC vuelve a la sección anterior.
   - Abrir el navegador de sonidos **dentro** del módulo, ocupando el bloque central, con la barra lateral marcando «LIBRERÍA».
   - Al elegir un sonido o pulsar ESC, se vuelve a la vista donde estabas (por ejemplo, la capa B del editor), sin cambiar de ruta.
5. **Activador de sección generalizado** (impacto medio, esfuerzo bajo). **Hecho en v40:** `useParamOn` + la clase `is-section-off` (con `.section-keep` para cabecera y encendido); se usa en los slots apagados y en los canales de la MEZCLADORA.
   - Un prop `active` en el contenedor de sección que aplique la misma atenuación a todo lo que tiene encendido: capas, slots del rack, inserts, ARP / SEQ y canales de la MEZCLADORA.
   - Que se ilumine al enfocar, como ya hacen los osciladores. Hoy cada pantalla lo resuelve a su manera.
6. **Interruptor de animaciones** (impacto medio en equipos lentos, esfuerzo bajo). **Hecho en v40:**
   - SETTINGS › PANTALLA › ANIMACIONES limita los frames en vivo que redibujan la interfaz (~30 / ~10 / ~4 por segundo);
   - quita transiciones y apaga los medidores en OFF.
   - En SETTINGS: ANIMACIONES ON / REDUCIDAS / OFF.
   - REDUCIDAS baja la frecuencia de los medidores (de ~30 a ~10 fps); OFF congela medidores y osciloscopios.
   - Respetar también `prefers-reduced-motion`.
   - Útil en vivo y en equipos que se traban.
7. **Tokens por sección** (impacto bajo, esfuerzo bajo). **Hecho en v40:** `data-section` en cada módulo define `--section-accent` (piano ámbar, synth cian, órgano coral) para la barra lateral y el navegador integrado.
   - Formalizar overrides por sección con `data-section="synth|piano|organ|fx"` en el contenedor, redefiniendo solo unas variables (acento, densidad, radio).
   - Así un módulo cambia de acento sin duplicar reglas CSS. Es el mismo principio que `SectionOverride`, con CSS.
8. **Fuentes de modulación siempre a mano** (impacto medio, esfuerzo medio; depende de la parte 3). *Pendiente:* los parámetros del rack todavía no son modulables.
   - Si los parámetros del rack pasan a ser modulables, una tira fija de fuentes (LFO A–D, MACRO 1–4) visible también en FX RACK, para arrastrarlas sobre los knobs de efectos sin volver al EDITOR.

### 8.4 Qué no tomar

- **La identidad visual:**
  - la paleta oscura con acentos morados y azules;
  - los paneles redondeados con sombra;
  - la tipografía;
  - los íconos de fuente de modulación;
  - el aspecto de los knobs con arco;
  - la pantalla 3D de la tabla tal como se ve.
- **La distribución exacta de la ventana:** header con 4 pestañas, columna de macros a la izquierda, columna de fuentes a la derecha y teclado abajo. Nuestra estructura (barra superior de módulos, barra lateral por módulo, rack) es propia y debe seguir así.
- **Los textos de Vital** («Set to Default Value»…): escribimos los nuestros en español.
- **El código de dibujo:** no hay nada que portar. Vital dibuja con OpenGL y JUCE y nosotros con React y SVG; lo útil son los patrones, que se reescriben desde cero.
- **El escalado por proporción fija:** nuestra interfaz es fluida y se audita en 1280×720–1920×1080 con `scripts/layout-audit.mjs`. Reescalar todo con letterbox desaprovecharía pantalla en monitores anchos.
