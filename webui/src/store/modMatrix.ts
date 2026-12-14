// Synth modulation matrix (v32.3): connections live in the engine (params.modMatrix);
// the UI drags a source chip onto any modulatable knob of the synth layers.
// Mirrors src/modules/SynthModMatrix.h.
import { useSyncExternalStore } from 'react';
import { api } from '../api/client';
import { engine } from './engine';
import { useEngine } from './hooks';
import { notify, runAction } from './notify';

export interface ModConnection { source: number; target: string; amount: number; bipolar: boolean; curve: number }

export const MOD_SOURCES = [
  { id: 0, name: 'WHEEL', voice: false, bipolar: false, color: '#ffb02e' },
  { id: 1, name: 'BEND', voice: false, bipolar: true, color: '#ff7a2e' },
  { id: 2, name: 'AFTERTOUCH', voice: false, bipolar: false, color: '#ff4fa8' },
  { id: 3, name: 'VELOCITY', voice: true, bipolar: false, color: '#9cff3a' },
  { id: 4, name: 'KEY', voice: true, bipolar: true, color: '#4fe3a1' },
  { id: 5, name: 'AMP ENV', voice: true, bipolar: false, color: '#2ee6c8' },
  { id: 6, name: 'FILTER ENV', voice: true, bipolar: false, color: '#3fd0ff' },
  { id: 7, name: 'LFO A', voice: false, bipolar: true, color: '#b07cff' },
  { id: 8, name: 'LFO B', voice: false, bipolar: true, color: '#b07cff' },
  { id: 9, name: 'LFO C', voice: false, bipolar: true, color: '#b07cff' },
  { id: 10, name: 'LFO D', voice: false, bipolar: true, color: '#b07cff' },
  { id: 11, name: 'RANDOM', voice: false, bipolar: true, color: '#f2d33b' },
  { id: 12, name: 'MACRO 1', voice: false, bipolar: false, color: '#ff6a6a' },
  { id: 13, name: 'MACRO 2', voice: false, bipolar: false, color: '#ff6a6a' },
  { id: 14, name: 'MACRO 3', voice: false, bipolar: false, color: '#ff6a6a' },
  { id: 15, name: 'MACRO 4', voice: false, bipolar: false, color: '#ff6a6a' },
  { id: 16, name: 'VOICE LFO', voice: true, bipolar: true, color: '#d58cff' },
  { id: 17, name: 'VOICE RAND', voice: true, bipolar: true, color: '#ffe36e' },
] as const;
export const MOD_CURVES = ['LIN', 'EXP', 'LOG', 'S'];
export const MOD_MAX = 32;

/** Modulatable layer parameters: suffix after "L<n>_" -> label. Voice targets accept every source. */
export const MOD_TARGETS: Record<string, string> = {
  cut: 'CUTOFF', vol: 'LEVEL', pan: 'PAN', semi: 'PITCH', det: 'FINE', res: 'RESO', filtEnv: 'FILT ENV', filtKT: 'FILT KEY',
  hpf: 'HPF', drive: 'DRIVE', atk: 'ATTACK', dec: 'DECAY', sus: 'SUSTAIN', rel: 'RELEASE', fAtk: 'F.ATTACK', fDec: 'F.DECAY',
  fSus: 'F.SUSTAIN', fRel: 'F.RELEASE', saw: 'SAW', pulse: 'PULSE', pw: 'PW', pwmDepth: 'PWM', pwmRate: 'PWM RATE', sub: 'SUB',
  noise: 'NOISE', osc2: 'OSC2', osc2Det: 'OSC2 DET', fmIndex: 'FM INDEX', fmRatio: 'FM RATIO', wtMorph: 'WT MORPH',
  uniDet: 'UNI DETUNE', uniSprd: 'UNI SPREAD', laMix: 'LA MIX', laRing: 'RING', analog: 'ANALOG', portamento: 'GLIDE',
  wheelVibrato: 'VIBRATO', seqGate: 'SEQ GATE',
  oscALevel: 'OSC A LEVEL', oscBLevel: 'OSC B LEVEL', oscBP1: 'OSC B P1', oscBP2: 'OSC B P2', oscBP3: 'OSC B P3', oscBFine: 'OSC B FINE',
  oscCLevel: 'OSC C LEVEL', oscCP1: 'OSC C P1', oscCP2: 'OSC C P2', oscCP3: 'OSC C P3', oscCFine: 'OSC C FINE',
  ringAB: 'RING A×B', fmCB: 'FM C→B', cutoff2Hz: 'CUTOFF 2', resonance2Q: 'RESO 2', filter2EnvAmt: 'FILT2 ENV', shaperDrive: 'SHAPER',
  wtSpecAmt: 'SPECTRAL', wtDistAmt: 'DISTORT',
  ...Object.fromEntries([0, 1, 2, 3, 4, 5].flatMap(u => ['mix', 'rate', 'depth', 'feedback'].map(f => [`fx${u}_${f}`, `FX${u + 1} ${f.toUpperCase()}`]))),
};
/** Targets that per-voice sources reach (src/modules/SynthModMatrix.h: voice targets + v39 voice fields). */
const VOICE_TARGETS = new Set([
  'cut', 'vol', 'pan', 'semi',
  'res', 'filtEnv', 'cutoff2Hz', 'resonance2Q', 'filter2EnvAmt', 'drive', 'shaperDrive', 'hpf', 'wtMorph', 'pw', 'osc2',
  'oscALevel', 'oscBLevel', 'oscCLevel', 'ringAB', 'fmCB', 'oscBP1', 'oscBP2', 'oscBP3', 'oscCP1', 'oscCP2', 'oscCP3', 'det',
  'atk', 'dec', 'sus', 'rel', 'fAtk', 'fDec', 'fSus', 'fRel', 'wtSpecAmt', 'wtDistAmt',
]);

/** Engines whose voices are rendered by our own code (SUSTRACTIVA 0, WAVETABLE 2): the only
 *  ones per-voice sources reach. DX7 (5) and MT-32 (6) run their own voices. */
const engineOf = (layer: number) => Math.round(engine.value(`L${layer + 1}_synthType`) ?? 0);
const hasOwnVoices = (type: number) => type !== 5 && type !== 6;

/** {layer, suffix, voice} when the parameter can be modulated. */
export function modTarget(id: string): { layer: number; suffix: string; voice: boolean; engineType: number } | null {
  const m = /^L([1-4])_(.+)$/.exec(id);
  if (!m || !(m[2] in MOD_TARGETS)) return null;
  const layer = +m[1] - 1;
  const engineType = engineOf(layer);
  return { layer, suffix: m[2], voice: VOICE_TARGETS.has(m[2]) && hasOwnVoices(engineType), engineType };
}
export const modTargetLabel = (id: string) => {
  const t = modTarget(id);
  return t ? `${'ABCD'[t.layer]} · ${MOD_TARGETS[t.suffix]}` : id;
};
export const modSource = (id: number) => MOD_SOURCES[id] ?? MOD_SOURCES[0];

export function useModConnections(): ModConnection[] {
  return useEngine(s => (s?.params as { modMatrix?: ModConnection[] } | undefined)?.modMatrix) ?? EMPTY;
}
const EMPTY: ModConnection[] = [];

export async function saveModConnections(list: ModConnection[], message?: string): Promise<boolean> {
  return Boolean(await runAction(() => api.synthModSet(list.slice(0, MOD_MAX)), message ?? 'Modulación actualizada'));
}

/** Adds source -> target (or selects it if it already exists). */
export async function connectMod(list: ModConnection[], source: number, target: string): Promise<void> {
  const t = modTarget(target);
  const src = modSource(source);
  if (!t) { notify('Este control no se puede modular', 'error'); return; }
  if (src.voice && !t.voice) {
    const why = t.engineType === 5 ? 'en DX7 la velocidad y las envolventes las gestionan sus operadores'
      : t.engineType === 6 ? 'en MT-32 la velocidad y las envolventes las gestiona el propio timbre'
      : 'este control es de toda la capa';
    notify(`${src.name} es por voz: ${why} (usa una fuente global)`, 'error');
    return;
  }
  if (list.some(c => c.source === source && c.target === target)) { notify('Esa conexión ya existe'); return; }
  if (list.length >= MOD_MAX) { notify(`Máximo ${MOD_MAX} conexiones`, 'error'); return; }
  await saveModConnections([...list, { source, target, amount: .25, bipolar: src.bipolar, curve: 0 }], `${src.name} → ${modTargetLabel(target)}`);
}

// ---------------------------------------------------------------- drag state (highlights drop targets)
let dragging: number | null = null;
const listeners = new Set<() => void>();
export function setModDragging(source: number | null) {
  dragging = source;
  document.body.classList.toggle('is-mod-dragging', source !== null);
  listeners.forEach(l => l());
}
export const useModDragging = () => useSyncExternalStore(cb => { listeners.add(cb); return () => listeners.delete(cb); }, () => dragging);
export const MOD_DRAG_TYPE = 'application/x-live-stage-mod';
