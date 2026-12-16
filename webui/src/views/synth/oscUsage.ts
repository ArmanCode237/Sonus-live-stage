// v37: which oscillator controls an engine / waveform actually uses, read from the engine
// (StageSynthModule::renderLayer). The editor shows only these, so no knob is inert.

/** Waveforms by family, for the grouped picker (indices into SYNTH_WAVES). */
export const SYNTH_WAVE_GROUPS: readonly { name: string; waves: readonly number[] }[] = [
  { name: 'CLÁSICAS', waves: [0, 1, 2, 3, 5, 34] },
  { name: 'ANALÓGICAS', waves: [8, 9, 31, 7, 32, 27, 16, 20, 19] },
  { name: 'ENSEMBLE', waves: [4, 33, 11, 21, 24, 28] },
  { name: 'DIGITALES', waves: [10, 25, 12, 14, 17, 29, 30, 35, 6] },
  { name: 'ADITIVAS', waves: [15, 18, 23, 22, 13, 26] },
];

/** One line per engine id (v38: 0, 2, 5 and 6 are the engines; the rest were removed). */
export const SYNTH_ENGINE_HINTS: readonly string[] = [
  'OSC A analógico/digital + OSC B·C (modelos Surge) → FILTRO 1/2 → SHAPER → amplificador',
  '',
  'Tablas de onda (fábrica, Surge o Vital): MORPH o POSICIÓN recorre la tabla · OSC B·C, FILTRO 2',
  '',
  '',
  'Voz DX7 completa (motor msfa): 6 operadores, editable',
  'Roland D-50 (síntesis LA, PicoFaceD5): sus cartuchos y patches propios, Upper + Lower con chorus, EQ y reverb',
  '',
];

export interface OscUsage {
  /** Mixer levels the waveform reads. */
  mix: { saw: boolean; pulse: boolean; sub: boolean; noise: boolean };
  /** Pulse width (and its PWM), and whether PWM moves it. */
  pw: boolean; pwm: boolean;
  /** OSC 2: level knob (with its role), tuning (SEMI / DETUNE), waveform buttons. */
  osc2Level: boolean; osc2Tune: boolean; osc2Wave: boolean;
  osc2Role?: string;
  wtTable: boolean;     // wavetable select
  wtMorph: boolean;     // WT MORPH
  /** The selected table has several frames (imported Vital table): MORPH scans them. */
  wtPosition: boolean;
  drive: boolean;       // DRIVE before the filter
  filter: boolean;      // the layer filter and envelopes are in the signal path
  filterType: boolean;  // LP12 / HP12 / … buttons apply
  ownVoice: boolean;    // DX7 / MT-32: the timbre comes from its own voice data
}

const PULSE_WAVES = new Set([1, 8, 9, 11, 21, 35]);
const OSC2_LEVEL_ROLE: Record<number, string> = {
  9: 'NIVEL OSC 2', 10: 'ÍNDICE FM', 14: 'PLEGADO', 29: 'DCW', 30: 'DCW RESONANTE', 31: 'NIVEL VCO 2',
  32: 'BARRIDO SYNC', 33: 'APERTURA',
};
const OSC2_TUNE_WAVES = new Set([7, 9, 10, 12, 31, 32]);

export function oscUsage(type: number, wave: number, tableFrames = 1): OscUsage {
  const multi = tableFrames > 1;
  const none = { saw: false, pulse: false, sub: false, noise: false };
  const base: OscUsage = {
    mix: none, pw: false, pwm: false, osc2Level: false, osc2Tune: false, osc2Wave: false,
    wtTable: false, wtMorph: false, wtPosition: false,
    drive: true, filter: true, filterType: true, ownVoice: false,
  };
  switch (type) {
    case 0: {   // SUBTRACTIVE: depends on the waveform
      const mixer = wave === 8 || wave === 9 || wave === 31;
      const pulse = PULSE_WAVES.has(wave) || wave === 31;   // TRIPLE VCO: VCO 2 can be a pulse
      return {
        ...base,
        mix: mixer ? { saw: true, pulse: wave !== 31, sub: true, noise: true } : none,
        pw: pulse, pwm: pulse && wave !== 35,
        osc2Level: wave in OSC2_LEVEL_ROLE, osc2Role: OSC2_LEVEL_ROLE[wave],
        osc2Tune: OSC2_TUNE_WAVES.has(wave), osc2Wave: wave === 9 || wave === 31,
        wtTable: wave === 6, wtMorph: wave === 6 && multi, wtPosition: wave === 6 && multi,
      };
    }
    case 2: return { ...base, wtTable: true, wtMorph: true, wtPosition: multi };
    case 5: case 6: return { ...base, drive: false, filter: false, filterType: false, ownVoice: true };
    default: return base;
  }
}
