# Análisis de Surge XT y plan para el SYNTH de Live Stage

Referencia: `improveRef/surge` (Surge XT, GPL-3.0-or-later). Live Stage es AGPL-3.0, compatible con GPL-3.0. No se copia código: los algoritmos se reimplementan en nuestro motor y se acredita a Surge donde se inspiran.

> Nota: los submódulos `libs/sst/sst-filters`, `sst-waveshapers` y `sst-basic-blocks` están vacíos en la copia de `improveRef`. Los filtros y los waveshapers se analizaron por su catálogo y su comportamiento (`FilterConfiguration.h`, `SurgeStorage.h`), no por su código.

---

## 1. Arquitectura de una voz en Surge

Cada **escena** (A / B) es un sintetizador completo. La cadena de una voz es:

```
OSC 1 ─┐                       ┌─ FILTRO 1 ─┐
OSC 2 ─┼─ MEZCLADOR ─ ruteo ──┤             ├─ (configuración) ─ VCA ─ pan / width ─ FX
OSC 3 ─┤  (+ ring 1×2, 2×3,    └─ FILTRO 2 ─┘   + WAVESHAPER + realimentación
RUIDO ─┘   ruido con color)
```

- **3 osciladores** por voz, cada uno con su **modelo** (12 tipos), afinación (octava, semitonos), keytrack, retrigger y **7 parámetros** propios del modelo.
- **Mezclador:**
  - nivel, mute, solo y **ruteo** a F1, F2 o ambos para cada fuente: OSC 1–3, RUIDO, RING 1×2 y RING 2×3;
  - el ruido tiene **color** (de grave a brillante).
- **FM entre osciladores:** `2 > 1`, `3 > 2 > 1` y `2 > 1 < 3`, con **FM DEPTH**.
- **Bloque de filtros:**
  - 2 filtros de ~36 tipos;
  - **8 configuraciones:** Serial 1/2/3, Dual 1/2, Stereo, Ring y Wide;
  - un **waveshaper** entre o después de los filtros, **FEEDBACK** del bloque y **BALANCE** F1/F2;
  - F2 puede seguir el cutoff de F1 (*offset*) y enlazar la resonancia.
- **2 envolventes** (filtro y amplitud) y **12 LFO** por escena (6 por voz y 6 de escena).
- **Moduladores:**
  - velocidad y velocidad de release, keytrack, aftertouch polifónico y de canal, rueda, bend;
  - 8 macros y aleatorios (alternante, bipolar, unipolar);
  - nota más grave, más aguda y última.

## 2. Osciladores (modelos)

| Modelo | Qué hace | Parámetros |
|---|---|---|
| **Classic** | Síntesis BLIT (impulsos convolucionados con sinc): una rampa más impulsos por segmento. SHAPE pasa de pulso (−100 %) a saw (0 %) y a doble saw (+100 %) | Shape, Width 1, Width 2, Sub Mix (sub-octava cuadrada), Sync, Unison voices / detune |
| **Modern** | DPW (*differentiated polynomial waveforms*): saw, pulso y triángulo sumables con signo | Saw, Pulse, Tri/Sine mix, Width, Sync, Unison |
| **Wavetable** | Tabla de N fotogramas con interpolación entre ellos | Morph (posición), Skew V/H (curva de la onda), Saturate, Formant (velocidad de lectura), Unison |
| **Window** | Un fotograma de la tabla leído a la velocidad del *formant* y multiplicado por una ventana. Formantes tipo vocal | Morph, Formant, Window (9 ventanas), Low/High cut, Unison |
| **Sine** | 32 formas derivadas del seno (cuadrantes invertidos, mitades, valor absoluto…) más **feedback** (auto-PM) | Shape, Feedback, Behavior, Low/High cut, Unison |
| **FM2** | Portadora senoidal con 2 moduladores de ratio entero | M1/M2 amount y ratio, offset, fase, feedback |
| **FM3** | Portadora más 3 moduladores (M3 a frecuencia fija) | M1/M2 amount y ratio, M3 amount y frecuencia, feedback |
| **String** | Guía de onda (Karplus-Strong): 2 cuerdas, un excitador y rigidez | Exciter (16 modos: burst o constante de ruido, ruido rosa, sine, tri, ramp, square, sweep…), nivel, decay de cada cuerda, detune 2, balance, stiffness |
| **S&H Noise** | Ruido sample & hold con correlación (de ruido blanco a escalones) y ancho | Correlation, Width, Low/High cut, Sync, Unison |
| **Alias** | Ondas digitales intencionalmente "sucias" (wrap, mask, bitcrush) | Shape, Wrap, Mask, Threshold, Bitcrush, Unison |
| **Twist** | Motores de Mutable Instruments Plaits | Engine, Harmonics, Timbre, Morph, LPG |
| **Audio In** | Entrada externa como oscilador | — |

**Unísono por oscilador:** cada modelo puede tener hasta 16 voces internas con detune en cents, distribuidas en estéreo.

### Wavetables

- **Formato `.wt` de Surge:**
  - cabecera `vawt`, `wave_size` (2–4096, potencia de 2) y `wave_count` (1–512);
  - flags: muestra / tabla, float32 / int16, rango int16 completo y metadatos XML.
- **También lee** `.wav` con fotogramas de 2048 muestras (formato Serum `clm`).
- **Biblioteca de fábrica:** 202 archivos en 7 categorías (Basic, Generated, Oneshot, Rhythmic, Sampled, Scripted y Waldorf), 6.8 MB.

## 3. Filtros (catálogo `sst-filters`)

| Grupo | Tipos |
|---|---|
| **Lowpass** | 12 dB y 24 dB SVF, Legacy Ladder (Moog), Vintage Ladder (Huovilainen / RK), K35 (Korg 35), Diode Ladder (TB-303), OB-Xd 2 y 4 polos, Cutoff Warp, Resonance Warp |
| **Bandpass** | 12 y 24 dB, OB-Xd 2 polos, Cutoff / Resonance Warp |
| **Highpass** | 12 y 24 dB, K35, OB-Xd 2 polos, Cutoff / Resonance Warp |
| **Notch** | 12 y 24 dB, OB-Xd, Cutoff / Resonance Warp |
| **Multi** | Cytomic SVF (multimodo), Tri-pole, OB-Xd Xpander (15 modos) |
| **Efecto** | Allpass, Comb + / −, Sample & Hold (reducción de muestreo) |

- **Subtipos:** cada filtro tiene variantes de carácter (*clean*, *driven*, *smooth* y, en el ladder, la compensación de ganancia).
- **Waveshaper** (`sst-waveshapers`, unas 43 curvas): Soft, Hard, Asym, Sine, Digital, Fuzz (varios), Rectifiers, Fold (simple, doble, Chebyshev, armónicos), Zamsat, OJD, etc.

## 4. Envolventes (`ADSRModulationSource.h`)

- **Dos modos:**
  - **DIGITAL:** la fase avanza linealmente y la salida se curva según la forma de cada etapa. ATTACK tiene 3 formas (√, lineal o cuadrática); DECAY y RELEASE se calculan sobre la curva elegida, así que el sustain se alcanza sin saltos.
  - **ANALOG:** simula un condensador que se carga hacia 1.5 V y conmuta a decay al pasar de 1 V (como un ADSR analógico de puerta). Si se suelta la tecla en el ataque, la release parte del nivel actual sin saltos.
- **Tiempos** en escala logarítmica (2^x segundos), con sincronización al tempo opcional.
- **Detalles:**
  - **Retrigger desde el nivel actual** en modo mono (`attackFrom(start)`): sin clics;
  - **uber-release:** una release muy rápida para robar voces;
  - **R gated:** la release se congela si el gate vuelve (en el modo analógico).

## 5. LFO (`LFOModulationSource.cpp`)

- **10 formas:** Sine, Triangle, Square, Sawtooth, Noise (suavizado y correlacionado), Sample & Hold, Envelope (el LFO como envolvente), Step Sequencer (16 pasos con loop, shuffle y disparos), MSEG (envolvente multisegmento dibujada) y Formula (Lua).
- **DEFORM** cambia según la forma:
  - en Sine, Tri y Saw hay tres curvas: `bend1` (curvatura parabólica, aplicada 2 veces), `bend2` (añade un seno de la fase) y `bend3` (desplazado un cuarto de ciclo);
  - en Square es el ancho de pulso;
  - en Noise y S&H es la correlación;
  - en Envelope es la curva (potencia).
- **Más parámetros:**
  - RATE (con sincronización al tempo), PHASE / SHUFFLE, AMPLITUDE (magnitud) y **UNIPOLAR**;
  - **TRIGGER MODE:** *freerun*, *keytrigger* o fase aleatoria.
- **Envolvente propia del LFO (DAHDSR):** DELAY, ATTACK, HOLD, DECAY, SUSTAIN y RELEASE escalan la salida. Con la forma "Envelope", el LFO *es* esa envolvente.
- **Alcance:** los LFO de voz se reinician con cada nota; los de escena son globales.

## 6. Comparación con nuestro SYNTH antes de v38 (v37)

| Bloque | Live Stage v37 | Surge XT |
|---|---|---|
| Osciladores | 1 oscilador por capa: 36 ondas fijas, mezcla DCO y OSC 2 simple | 3 osciladores de 12 modelos |
| Modulación entre osciladores | sync y ring dentro de algunas ondas | FM 2>1, 3>2>1, 2+3>1; ring 1×2 y 2×3; sync por oscilador |
| Ruido | blanco y rosa en algunas ondas | fuente propia con color |
| Filtros | 1 filtro, 6 tipos | 2 filtros, ~36 tipos, 8 configuraciones |
| Saturación | DRIVE antes del filtro | waveshaper de ~43 curvas más feedback |
| Envolventes | analógicas exponenciales, sin formas | modos DIGITAL / ANALOG y formas de A, D y R |
| LFO | 1 por capa, 6 formas, delay y fade | 12 por escena, 10 formas, deform, DAHDSR, unipolar y modos de disparo |
| Wavetables | 48 de fábrica más Vital | biblioteca de 202 `.wt` y `.wav` |

## 7. Qué adoptó Live Stage (v38)

Decisión del usuario: solo **4 tipos de síntesis**, **SUSTRACTIVA, WAVETABLE, FM · DX7 y LA · MT-32**. Se eliminaron FM 2-OP, FM4, LA HYBRID y LA32. Sus 48 presets de fábrica se reemplazaron por presets nuevos (`tools/build_v38_presets.py`), y los patches antiguos se migran solos al cargarse (`synthMigrateLegacyEngine`).

| Bloque | v38 (implementado) |
|---|---|
| Osciladores | el oscilador principal (las 36 ondas de siempre, o la wavetable) más **OSC B** y **OSC C**, cada uno con modelo propio: CLASSIC, SINE, WAVETABLE, FM, STRING (Karplus-Strong), NOISE y SUPER (7 saws); octava, semitonos, fino, nivel y sync |
| Mezcla | nivel de cada oscilador, **RING A×B** y **FM C→B** |
| Filtros | **FILTRO 1 y FILTRO 2** de 15 tipos (SVF 12 dB LP/HP/BP/notch, ladder 4 polos, SVF 24 dB LP/HP/BP, K35 LP/HP, DIODE, COMB +/−, VOWEL), en **serie** o **paralelo**; FILTRO 2 con cutoff, resonancia, envolvente y keytrack propios |
| Waveshaper | 8 curvas (SOFT, HARD, ASYM, SINE, FOLD, DIGITAL, FUZZ, RECT) con DRIVE y bloqueo de DC, entre los filtros |
| Envolventes | AMP y FILTRO con modo **ANALOG** (exponencial, el de siempre) o **DIGITAL** (tiempo lineal y forma RÁPIDA / LINEAL / LENTA por etapa, como Surge) |
| LFO | 8 formas (más RAMP ↓ y ENV), **DEFORM** (curvatura o ancho de pulso), **UNIPOLAR**, **FASE** de inicio y **FASE AL AZAR** con key sync |
| Wavetables | lector de `.wt` (`importSurgeWavetable`), **28 tablas de Surge XT** incluidas en `presets/synth/wavetables/surge` (crédito en su `CREDITS.txt`), importación de `.wt` y `.vitaltable`; banco de hasta 192 tablas |
| FM · DX7 | msfa (Dexed) sin cambios; **editor de voz** completo (VCED) por `POST /api/synth/dx7/edit` |
| LA · MT-32 | Munt sin cambios; **editor de timbre** completo (246 bytes, área temporal del Part 1 por sysex) por `POST /api/synth/mt32/edit` |
| D-50 | cada tono es un **timbre MT-32 editable** (misma estructura de parciales LA32); los parciales PCM se tocan como parciales sintéticos |

No se adoptó (queda como trabajo futuro): las configuraciones Stereo / Ring / Wide del bloque de filtros, el feedback del bloque, la envolvente DAHDSR del LFO, MSEG, el step sequencer del LFO y los modelos WINDOW, MODERN y FM3 de Surge.
