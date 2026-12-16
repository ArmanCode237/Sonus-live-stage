// Display metadata for parameters: unit, response curve and readout text.
// Ranges come from the engine catalogue (GET /api/control → parameters).

export type Unit = 'Hz' | 's' | 'ms' | '%' | 'dB' | 'st' | 'ct' | 'pan' | 'oct' | 'int' | 'bool' | 'x' | 'bpm' | 'raw';

export interface ParamSpec {
  id: string;
  min: number;
  max: number;
  unit: Unit;
  /** Logarithmic knob response (frequencies and times). */
  log: boolean;
  /** Integer steps (modes, semitones, voices). */
  step?: number;
  /** Value restored on double-click. */
  defaultValue: number;
}

const UNIT_RULES: [RegExp, Unit][] = [
  [/(Unipolar|RandStart)$/, 'bool'],                  // v38 LFO switches
  [/^pianoZone\dOct$/, 'oct'],                     // v46 piano layer octave (PERFORM knob)
  [/_osc[BC](Oct|Table)$|_filterRouting$|Shape$/, 'int'], // v38 OSC B/C octave and table, filter routing, envelope shapes
  [/_osc[BC]Fine$/, 'ct'],
  [/_uniStack$/, 'int'],                              // v39 unison stack style
  [/_uniPower$/, 'x'],                                // v39 detune power (-5..5)
  [/_wt(Spec|Dist)Type$/, 'int'],                     // v39 wavetable spectral morph / distortion type
  [/_eq(Hp|Lp)Slope$/, 'int'],                       // v32.4 synth layer EQ slopes (12 / 24 / 48)
  [/MacroCutoff$/, 'x'],                              // global brightness: cutoff multiplier 0.1–2.0, not a frequency
  [/_velCut$/, '%'],                                  // velocity → cutoff amount 0–1, not a frequency
  [/^L\d_lfoPitch$/, 'ct'],                           // per-layer LFO → pitch depth, ±1200 cents
  [/(Enabled|On|^en$|_en$|_on$|Mono|Legato|Invert|Sync$|_sync$|PingPong|TempoSync|softRelease|Fast$|VoiceMaster|_seqOn$)/, 'bool'],
  [/(Bpm|bpm)$/, 'bpm'],
  [/(Pan|pan|_pan|lfoPan)$/, 'pan'],
  [/(Tune|tune|Cents|_det|osc2Det|Detune|uniDet|wheelVibrato$|WheelVibratoDepth)$/, 'ct'],
  [/(semi|Semi|Trans|transpose|ShiftSt|slide|Slide|keyTrans)$/, 'st'],
  [/(oct|octave|WheelCutoff|wheelCutoff|synthWheelGlobalCutoff)$/, 'oct'],
  [/(Db|dB|Gain\d?$|EqG\d|WheelAmp$|wheelAmp$|GlobalAmpDb|Gain$|^L\d_gain$|_eqG\d$)/, 'dB'],
  [/(Hz|Freq\d?$|cutoff|Cut$|_cut$|lowCut|highCut|hpf|EqHP|EqLP|EqF\d|Eq1$|Eq2$|Tone$|Rate\d?$|rate$|_rate|RateHz|VibRate|pwmRate|lfoRate|chorusTone|VibratoRate)/i, 'Hz'],
  [/(Ms|_time$|Time$|DelayTime|delayTimeMs|PreDelay|_predelay)$/, 'ms'],
  [/(Sec$|attack|decay|release|Atk$|Dec$|Rel$|trDecay|lfoDelay|lfoFade|_atk$|_dec$|_rel$|fAtk|fDec|fRel|PortTime|portamento$|Portamento$)/, 's'],
  [/(Res$|_res$|resonance|EqQ\d|^eqQ\d|_eqQ\d$|fmRatio|fmIndex|op\dRatio|Q$)/, 'x'],
  [/(Type|Mode|Wave|wave|Model|Algo|Harmonic|Division|division|Voices|voices|unison|wtIdx|Steps|maxVoices|touch|Low$|High$|keyLow|keyHigh|seqStep\d+|lfoPitch|lfoCutoff|synthLfoPitch|synthLfoCutoff|synthPresetId)$/, 'int'],
];
const LINEAR_HZ = /(lfoRate|Rate|rate|VibRate|pwmRate|VibratoRate)/;

// v41 presentation layer: volume controls read 0–100 = their position in the real range
// (toNorm × 100, the same linear / log curve the knob and fader already use). Engine value,
// range, curve, steps, mappings and saved data are untouched; only the readout and typed entry
// convert. Gains, EQ, thresholds and meters keep their dB / real units.
const VOLUME_IDS = /^(volume|pianoVolume|synthMasterVol|organVolume|pianoLayerVol\d+|L\d_vol)$/;
export const isVolumeSpec = (spec: ParamSpec) => spec.unit === '%' && VOLUME_IDS.test(spec.id);
/** 0–100 readout of a volume (unrounded); the readout shows it rounded to a whole number. */
export const volumeDisplay = (spec: ParamSpec, value: number) => toNorm(spec, value) * 100;

export function inferUnit(id: string): Unit {
  for (const [re, unit] of UNIT_RULES) if (re.test(id)) return unit;
  return '%';
}

export function makeSpec(id: string, min: number, max: number): ParamSpec {
  const unit = inferUnit(id);
  const positive = min > 0;
  const log = positive && max / min >= 40 && (unit === 'Hz' ? !LINEAR_HZ.test(id) : unit === 's' || unit === 'ms');
  const step = unit === 'int' || unit === 'bool' || unit === 'st' && /semi|Semi|Trans|transpose|keyTrans/.test(id) || unit === 'oct' && /oct$|octave$|^pianoZone\dOct$/.test(id) ? 1 : undefined;
  // Multipliers rest at ×1 (neutral) when their range includes it.
  const defaultValue = unit === 'pan' || (min < 0 && max > 0) ? 0 : unit === 'x' && /MacroCutoff$/.test(id) && min < 1 && max > 1 ? 1 : min;
  return { id, min, max, unit, log, step, defaultValue };
}

/** 0..1 knob position ↔ engine value. */
export function toNorm(spec: ParamSpec, value: number): number {
  const v = Math.min(spec.max, Math.max(spec.min, value));
  if (spec.max === spec.min) return 0;
  return spec.log ? Math.log(v / spec.min) / Math.log(spec.max / spec.min) : (v - spec.min) / (spec.max - spec.min);
}
export function fromNorm(spec: ParamSpec, norm: number): number {
  const n = Math.min(1, Math.max(0, norm));
  let v = spec.log ? spec.min * (spec.max / spec.min) ** n : spec.min + n * (spec.max - spec.min);
  if (spec.step) v = Math.round(v / spec.step) * spec.step;
  return Math.min(spec.max, Math.max(spec.min, v));
}

const trim = (n: number, digits: number) => Number(n.toFixed(digits)).toString();

export function formatValue(spec: ParamSpec, value: number | undefined): string {
  if (value === undefined || Number.isNaN(value)) return '—';
  switch (spec.unit) {
    case 'bool': return value >= 0.5 ? 'ON' : 'OFF';
    case 'Hz': return value >= 1000 ? `${trim(value / 1000, 2)} kHz` : value < 10 ? `${trim(value, 2)} Hz` : `${Math.round(value)} Hz`;
    case 's': return value < 1 ? `${Math.round(value * 1000)} ms` : `${trim(value, 2)} s`;
    case 'ms': return `${Math.abs(value - Math.round(value)) < 0.05 ? Math.round(value) : trim(value, 1)} ms`;
    case 'dB': return `${value > 0 ? '+' : ''}${trim(value, 1)} dB`;
    case 'st': return `${value > 0 ? '+' : ''}${trim(value, 1)} st`;
    case 'ct': return `${value > 0 ? '+' : ''}${trim(value, 1)} ct`;
    case 'oct': return `${value > 0 ? '+' : ''}${trim(value, 2)} oct`;
    case 'pan': return Math.abs(value) < 0.02 ? 'C' : value < 0 ? `L${Math.round(-value * 100)}` : `R${Math.round(value * 100)}`;
    case 'int': return String(Math.round(value));
    case 'bpm': return `${Math.abs(value - Math.round(value)) < 0.05 ? Math.round(value) : trim(value, 1)} BPM`;
    case 'x': return /MacroCutoff$/.test(spec.id) ? `×${value.toFixed(2)}` : trim(value, 2);
    case 'raw': return trim(value, 3);
    default: {
      if (isVolumeSpec(spec)) return String(Math.round(volumeDisplay(spec, value)));
      // Percent of the parameter range (levels 0..1.5 show 150 %).
      const pct = spec.max <= 2 && spec.min >= -2 ? value * 100 : ((value - spec.min) / (spec.max - spec.min)) * 100;
      // Whole percents as before; a typed decimal (72.5 %) stays visible.
      return Math.abs(pct - Math.round(pct)) < 0.05 ? `${Math.round(pct)} %` : `${trim(pct, 1)} %`;
    }
  }
}

// ---------------------------------------------------------------- v36 editing steps
// Two grids per parameter, both in the unit the readout shows:
//  coarse = drag / wheel / arrow keys: whole units (1 ct, 1 dB, 1 %, 1 ms, 1 Hz, 1 BPM…),
//           so a knob lands on clean values (TUNE 0, +7, +12 ct, VOLUME 80 %…);
//  fine   = Shift: the last digit the readout shows (0.1 dB, 0.01 s, 0.1 %…).
// Typed values (parseEntry) are not quantized: any decimal can be entered.

const pctSpan = (spec: ParamSpec) => (spec.max <= 2 && spec.min >= -2 ? 1 : spec.max - spec.min);

/** Coarse step (engine units) around `value`. */
export function coarseStep(spec: ParamSpec, value: number): number {
  if (spec.step) return spec.step;
  const a = Math.abs(value);
  switch (spec.unit) {
    case 'ct': case 'st': case 'dB': case 'bpm': case 'ms': return 1;
    case 'pan': return 0.01;
    case 's': return a < 1 ? 0.001 : a < 10 ? 0.01 : 0.1;
    case 'Hz': return a < 10 ? 0.01 : a < 1000 ? 1 : 10;
    case 'oct': case 'x': return 0.01;
    case 'raw': return 0.001;
    default: return pctSpan(spec) / 100;           // 1 %
  }
}
/** Fine step (Shift): the readout's own resolution. */
export function fineStep(spec: ParamSpec, value: number): number {
  if (spec.step) return spec.step;
  switch (spec.unit) {
    case 'ct': case 'st': case 'dB': return 0.1;
    case 'ms': case 'bpm': return 0.1;
    case 's': return Math.abs(value) < 1 ? 0.0001 : 0.001;
    case 'Hz': return Math.abs(value) < 1000 ? 0.01 : 1;
    case 'pan': return 0.001;
    case 'oct': case 'x': return 0.001;
    case 'raw': return 0.0001;
    default: return pctSpan(spec) / 1000;          // 0.1 %
  }
}
const clampSpec = (spec: ParamSpec, v: number) => Math.min(spec.max, Math.max(spec.min, v));
/** Snaps to the coarse (or fine) grid, within the range. Min / max stay reachable. */
export function quantize(spec: ParamSpec, value: number, fine = false): number {
  const v = clampSpec(spec, value);
  if (v <= spec.min || v >= spec.max) return v;
  const step = fine ? fineStep(spec, v) : coarseStep(spec, v);
  // For % the grid is anchored at the range start (a 0.05–1 range still lands on 1 % steps).
  const origin = spec.unit === '%' && pctSpan(spec) !== 1 ? spec.min : 0;
  const q = origin + Math.round((v - origin) / step) * step;
  return clampSpec(spec, Number(q.toFixed(6)));
}
/** One keyboard / wheel step: `steps` grid units from `value`. */
export function stepValue(spec: ParamSpec, value: number, steps: number, fine = false): number {
  const step = fine ? fineStep(spec, value) : coarseStep(spec, value);
  if (spec.step) return clampSpec(spec, value + steps * step);
  const origin = spec.unit === '%' && pctSpan(spec) !== 1 ? spec.min : 0;
  const pos = (value - origin) / step;
  const onGrid = Math.abs(pos - Math.round(pos)) < 1e-6;
  // From a typed value between grid points (e.g. -3.5 ct) the first step goes to the
  // neighbouring whole unit in that direction (-3 / -4), not past it.
  const base = onGrid ? Math.round(pos) : steps > 0 ? Math.floor(pos) : Math.ceil(pos);
  const next = clampSpec(spec, Number((origin + (base + steps) * step).toFixed(6)));
  // Crossing a grid boundary (e.g. 999 → 1000 Hz) lands on the arrival side's grid.
  const snapped = quantize(spec, next, fine);
  return snapped === value ? next : snapped;
}

/** A number written by the user or shown by a readout, in comparable base units:
 *  times in ms, frequencies in Hz, pan L/R as −/+, ON/OFF as 1/0. Undefined if none. */
export function readNumber(text: string): { n: number; unit: string } | undefined {
  const t = text.trim().replace(/±/g, '').replace(/−/g, '-').replace(/,(?=\d)/g, '.').toLowerCase();
  if (/^(on|sí|si|yes)$/.test(t)) return { n: 1, unit: 'bool' };
  if (/^(off|no)$/.test(t)) return { n: 0, unit: 'bool' };
  if (/^c(enter|entro)?$/.test(t)) return { n: 0, unit: 'pan' };
  const pan = /^([lr])\s*(\d+(?:\.\d+)?)/.exec(t);
  if (pan) return { n: (pan[1] === 'l' ? -1 : 1) * Number(pan[2]), unit: 'pan' };
  const m = /^×?\s*([+-]?\d*\.?\d+(?:e[+-]?\d+)?)\s*([a-zµ%:°]*)/.exec(t);
  if (!m) return undefined;
  let n = Number(m[1]); const u = m[2];
  if (!Number.isFinite(n)) return undefined;
  if (u === 'k' || u === 'khz') { n *= 1000; return { n, unit: 'hz' }; }
  if (u === 's' || u === 'seg' || u === 'sec') { n *= 1000; return { n, unit: 'ms' }; }
  if (u === 'µs' || u === 'us') { n /= 1000; return { n, unit: 'ms' }; }
  return { n, unit: u };
}

/** Unit the readout shows now ('ms' / 's' / 'hz' / 'khz' …), used for a bare typed number. */
function shownUnit(text: string): string {
  const m = /[\d.]\s*([a-zA-Z%µ]+)/.exec(text);
  return m ? m[1].toLowerCase() : '';
}

/**
 * Value typed by the user → engine value, or undefined if it cannot be read.
 * A bare number uses the unit the readout is showing ("250" while it shows "120 ms" = 250 ms);
 * a unit can always be typed: 250ms, 1.5s, 2k, 440Hz, -3dB, L30, C, ON.
 * `format` (custom readouts) is inverted numerically: the knob position whose readout
 * matches the typed number.
 */
export function parseEntry(spec: ParamSpec, text: string, current: number, format?: (v: number) => string): number | undefined {
  const typed = readNumber(text);
  if (!typed) return undefined;
  const shown = format ? format(current) : formatValue(spec, current);
  let { n } = typed;
  if (typed.unit === '') {
    const u = shownUnit(shown);
    // Bare numbers follow the display, except an obvious Hz / ms value while kHz / s is shown.
    if (u === 'khz' && Math.abs(n) < 20) n *= 1000;
    else if (u === 's' && Math.abs(n) < 20) n *= 1000;
  }
  if (format) return invertFormat(spec, n, format);
  let v: number;
  switch (spec.unit) {
    case 'bool': v = n >= 0.5 ? 1 : 0; break;
    case 's': v = n / 1000; break;                         // readNumber gives ms
    case 'pan': v = n / 100; break;
    case '%':
      if (isVolumeSpec(spec)) { v = fromNorm(spec, n / 100); break; } v = pctSpan(spec) === 1 ? n / 100 : spec.min + (n / 100) * (spec.max - spec.min); break;
    default: v = n;
  }
  if (spec.step) v = Math.round(v / spec.step) * spec.step;
  return clampSpec(spec, v);
}

/** Knob position whose (custom) readout is closest to `target`: scan, then bisect. */
function invertFormat(spec: ParamSpec, target: number, format: (v: number) => string): number | undefined {
  const read = (norm: number) => readNumber(format(fromNorm(spec, norm)))?.n;
  const N = 256;
  let best = 0, bestErr = Infinity;
  const samples: (number | undefined)[] = [];
  for (let i = 0; i <= N; i++) {
    const r = read(i / N); samples.push(r);
    if (r !== undefined && Math.abs(r - target) < bestErr) { bestErr = Math.abs(r - target); best = i / N; }
  }
  if (bestErr === Infinity) return undefined;
  // Refine inside the bracket around the best sample (monotonic there).
  let lo = Math.max(0, best - 1 / N), hi = Math.min(1, best + 1 / N);
  const rising = (read(hi) ?? 0) >= (read(lo) ?? 0);
  for (let k = 0; k < 30; k++) {
    const mid = (lo + hi) / 2, r = read(mid);
    if (r === undefined) break;
    if ((r < target) === rising) lo = mid; else hi = mid;
  }
  const a = read(lo), b = read(hi);
  const norm = a !== undefined && b !== undefined && Math.abs(b - target) < Math.abs(a - target) ? hi : lo;
  return fromNorm(spec, norm);
}
