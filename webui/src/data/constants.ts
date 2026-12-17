// Display catalogues shared with the C++ engine. Indices are engine values.

export const SYNTH_WAVES: readonly string[] = [
  'SAW', 'PULSE', 'TRI', 'SINE', 'SUPERSAW', 'NOISE', 'WT', 'HARD SYNC', 'JUNO DCO', 'JUPITER DUAL',
  '2-OP FM', 'SUPERPULSE', 'RING MOD', 'VOX CHOIR', 'WAVEFOLDER', 'HARMONIC SINE', 'RAZOR', 'PHASE WARP',
  'HARMONIC ORGAN', 'SPECTRAL SAW', 'SAT SAW', 'PWM ENSEMBLE', 'BELL METAL', 'OCTAVE FIFTH', 'REESE DUAL',
  'FM GLASS', 'VOCAL SPECTRAL', 'BRIGHT SYNC', 'TRI ENSEMBLE',
  // v31
  'PD SAW', 'PD RESO', 'TRIPLE VCO', 'SYNC SWEEP', 'HYPERSAW', 'PINK NOISE', '8-BIT PULSE',
];
/** Waveforms offered as quick buttons; the rest live in the full list. */
export const SYNTH_QUICK_WAVES: readonly number[] = [0, 1, 2, 3, 4, 6, 10];
/** v38: 0-5 historical, 6-14 added from the Surge study (engine order). */
export const SYNTH_FILTER_TYPES: readonly string[] = ['LP12', 'HP12', 'BP12', 'NOTCH', 'LP24 LADDER', 'LP24 OTA',
  'LP24', 'HP24', 'BP24', 'K35 LP', 'K35 HP', 'DIODE', 'COMB +', 'COMB −', 'VOWEL'];
/** Filter types in picker groups (indices into SYNTH_FILTER_TYPES). */
export const SYNTH_FILTER_GROUPS: readonly { name: string; types: readonly number[] }[] = [
  { name: 'PASA BAJOS', types: [0, 6, 4, 5, 9, 11] },
  { name: 'PASA ALTOS · BANDA', types: [1, 7, 10, 2, 8, 3] },
  { name: 'EFECTO', types: [12, 13, 14] },
];
export const SYNTH_FILTER_ROUTINGS: readonly string[] = ['SERIE', 'PARALELO'];
/** v39 unison STACK styles (pitch of each pair of copies, centre outwards). */
export const SYNTH_UNISON_STACKS: readonly string[] = ['NORMAL', 'CENTRO -1 OCT', 'CENTRO -2 OCT', 'OCTAVA', '2 OCTAVAS', 'QUINTA', '2 QUINTAS', 'ACORDE MAYOR', 'ACORDE MENOR', 'ARMÓNICOS', 'ARM. IMPARES'];
/** v39 WAVETABLE spectral morphs (SynthWtSpectral.h, after Vital) and their effect. */
export const SYNTH_WT_SPECTRAL: readonly string[] = ['OFF', 'VOCODE', 'FORM SCALE', 'HARM SCALE', 'INHARM SCALE', 'SMEAR', 'RANDOM AMP', 'LOW PASS', 'HIGH PASS', 'PHASE DISP', 'SHEPARD', 'SKEW'];
export const SYNTH_WT_SPECTRAL_HINTS: readonly string[] = [
  'Sin morph espectral: la tabla suena tal cual.',
  'Desplaza los formantes sin cambiar la afinación (centro = sin cambio).',
  'Desplaza los formantes con más recorrido (centro = sin cambio).',
  'Separa o junta los armónicos: más brillante y metálico (centro = sin cambio).',
  'Estira los armónicos de forma no armónica: campanas (centro = sin cambio).',
  'Difumina cada armónico hacia el anterior.',
  'Cambia el nivel de cada armónico al azar; AMOUNT recorre 16 combinaciones.',
  'Filtro espectral perfecto: corta los armónicos por encima de AMOUNT.',
  'Filtro espectral perfecto: corta los armónicos por debajo de AMOUNT.',
  'Gira la fase de cada armónico: hueco, tipo «láser» (centro = sin cambio).',
  'Funde el ciclo con su octava superior (ilusión de subida infinita).',
  'Cada banda lee otro fotograma de la tabla (solo tablas de varios fotogramas).',
];
/** v39 WAVETABLE phase distortions. */
export const SYNTH_WT_DISTORT: readonly string[] = ['OFF', 'SYNC', 'FORMANT', 'QUANTIZE', 'BEND', 'SQUEEZE', 'PULSE'];
export const SYNTH_WT_DISTORT_HINTS: readonly string[] = [
  'Sin distorsión de fase.',
  'Lee el ciclo más rápido y lo reinicia, como un hard sync (centro = sin cambio).',
  'Sync con ventana: desplaza los formantes sin el chasquido del reinicio.',
  'Cuantiza la fase: escalones de bitcrusher dentro del ciclo.',
  'Curva la fase: acelera una mitad del ciclo y frena la otra (centro = sin cambio).',
  'Comprime el ciclo hacia el centro o los extremos (centro = sin cambio).',
  'Lee el ciclo en una parte del periodo y deja el resto en silencio.',
];
export const SYNTH_SHAPERS: readonly string[] = ['OFF', 'SOFT', 'HARD', 'ASYM', 'SINE', 'FOLD', 'DIGITAL', 'FUZZ', 'RECT'];
export const SYNTH_ENV_MODES: readonly string[] = ['ANALOG', 'DIGITAL'];
export const SYNTH_ENV_SHAPES: readonly string[] = ['RÁPIDA', 'LINEAL', 'LENTA'];
/** v38 OSC B / OSC C models (engine order) and the meaning of P1-P3 per model ('' = unused). */
export const SYNTH_OSC_MODELS: readonly string[] = ['OFF', 'CLASSIC', 'SINE', 'WAVETABLE', 'FM', 'STRING', 'NOISE', 'SUPER'];
export const SYNTH_OSC_MODEL_PARAMS: readonly (readonly [string, string, string])[] = [
  ['', '', ''],
  ['SHAPE', 'WIDTH', 'SUB'],
  ['FORMA', 'FEEDBACK', 'FOLD'],
  ['POSICIÓN', 'FORMANT', 'SATURA'],
  ['RATIO', 'INDEX', 'FEEDBACK'],
  ['DECAY', 'TONE', 'EXCITER'],
  ['CORREL', 'TONE', ''],
  ['DETUNE', 'MIX', ''],
];
export const SYNTH_SINE_SHAPES: readonly string[] = ['SINE', 'HALF', 'ABS', 'PULSE', 'SQUARE', 'TRI', '+OCT', 'BELL'];
export const SYNTH_OSC2_WAVES: readonly string[] = ['SAW', 'PULSE', 'TRI'];
export const SYNTH_LFO_WAVES: readonly string[] = ['SINE', 'TRI', 'SAW', 'SQUARE', 'S&H', 'RANDOM', 'RAMP ↓', 'ENV'];
/** Engine names by id. v38 keeps four engines (ids 0, 2, 5, 6); 1, 3, 4 and 7 were removed
 *  and old patches migrate to them on load. */
export const SYNTH_SYNTHESIS_TYPES: readonly string[] = ['SUBTRACTIVE', 'FM 2-OP', 'WAVETABLE', 'FM4', 'LA HYBRID', 'DX7', 'D-50', 'LA32'];
export const SYNTH_ENGINE_IDS: readonly number[] = [0, 2, 5, 6];
/** v48: engine 6 is the D-50 (LA synthesis, PicoFaceD5); MT-32 timbres only survive in old patches. */
export const SYNTH_ENGINE_LABELS: readonly string[] = ['SUSTRACTIVA', 'WAVETABLE', 'FM · DX7', 'D-50'];

export const SYNTH_TRANSIENTS: readonly string[] = ['BREATH', 'MALLET', 'PLUCK', 'CHIFF', 'CLICK', 'GLASS', 'BOW', 'SPIT FM'];
export const SYNTH_VOICE_MODES: readonly string[] = ['POLY', 'MONO', 'LEGATO'];
export const SYNTH_GLIDE_MODES: readonly string[] = ['TIME', 'RATE'];
/** Engine order (SynthLayerConfig::wheelMode): 0 vibrato, 1 custom routes, 2 both, 3 off. */
export const SYNTH_WHEEL_MODES: readonly string[] = ['VIBRATO', 'CUSTOM', 'VIB+CUSTOM', 'OFF'];
export const SYNTH_LAYER_NAMES: readonly string[] = ['A', 'B', 'C', 'D'];
export const SYNTH_WAVETABLES: readonly string[] = [
  'Sine', 'Triangle', 'Square', 'Saw', 'Organ', 'Bell', 'Warm Pulse', 'Shimmer', 'Glass', 'Vowel A', 'Vowel O',
  'Metal', 'Analog Formant', 'Hollow', 'Octave', 'Bright Strings', 'Soft Reed', 'Lunar', 'Crystal', 'Nasal',
  'Spectrum', 'Fifth', 'Harmonic', 'Motion', 'Vox Bloom', 'PWM Silk', 'Celesta', 'Reese Spectrum', 'Reed Brass',
  'Digital Choir', 'Sparkle', 'Reso Motion', 'Glass Reed', 'Soft Mallet', 'Aero Pad', 'Acid Formant',
  'Pulse 25', 'Pulse 12', 'Choir Ahh', 'Choir Ooh', 'Clav', 'Harpsichord', 'Vibes', 'Breath Flute', 'Digital Bass',
  'E-Piano Tine', 'Nasal Brass', 'Hollow Square',
];

export const ORGAN_MODELS: readonly string[] = [
  'B3 TONEWHEEL', 'VOX CONTINENTAL', 'FARFISA COMPACT', 'PIPE ORGAN',
  'B3 VINTAGE MELLOW', 'B3 CONCERT BRIGHT', 'COMBO TRANSISTOR', 'THEATRE PIPE',
];
export const ORGAN_VIBRATO_MODES: readonly string[] = ['OFF', 'V1', 'V2', 'V3', 'C1', 'C2', 'C3'];
export const DRAWBAR_FOOTAGES: readonly string[] = ["16'", "5⅓'", "8'", "4'", "2⅔'", "2'", "1⅗'", "1⅓'", "1'"];
/** Percussion harmonic values understood by the engine (2nd / 3rd). */
export const ORGAN_PERC_HARMONICS: readonly { value: number; label: string }[] = [
  { value: 2, label: '2ND' }, { value: 3, label: '3RD' },
];

export const REVERB_TYPES: readonly string[] = ['ROOM', 'PLATE', 'HALL', 'SHIMMER'];
export const SHIMMER_PITCH_MODES: readonly string[] = ['BYPASS', 'SINGLE', 'DUAL', 'SINGLE REV', 'DUAL REV'];
export const SHIMMER_SPATIAL_MODES: readonly string[] = ['MONO', 'SMALL ST', 'MEDIUM ST', 'BIG ST'];
export const SHIMMER_COLOR_MODES: readonly string[] = ['BRIGHT', 'DARK'];
export const NOTE_DIVISIONS: readonly string[] = [
  'REDONDA', 'REDONDA ·', 'BLANCA ·', 'BLANCA', 'BLANCA 3', 'NEGRA', 'NEGRA ·', 'CORCHEA', 'CORCHEA ·',
  'SEMICORCHEA', 'SEMICORCHEA ·', 'FUSA', 'FUSA ·', 'NEGRA 3', 'CORCHEA 3', 'SEMICORCHEA 3',
];
export const KEYBOARD_TOUCH: readonly string[] = ['LIGHT', 'NORMAL', 'HEAVY'];

export const PIANO_LAYER_COUNT = 5;
export const SYNTH_LAYER_COUNT = 4;
/** v56 global program bank: 16 slots (backend kProgramSlots), shown as two banks (A, B) of
 *  2 rows × 4 pads. All 16 are preloaded; a slot can be empty until the user stores into it. */
export const PROGRAM_SLOTS = 16;
export const PROGRAM_BANK_SIZE = 8;

const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
/** MIDI note number → name (60 = C4). */
export function noteName(note: number): string {
  const n = Math.max(0, Math.min(127, Math.round(note)));
  return `${NOTE_NAMES[n % 12]}${Math.floor(n / 12) - 1}`;
}
