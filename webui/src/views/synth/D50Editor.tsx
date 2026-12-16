// v45 D-50 patch editor: the 448 bytes of a native D-50 patch on an LA · MT-32 layer
// (PicoFaceD5), edited live through POST /api/synth/d50/edit (what sounds goes on, as a
// SysEx edit on the D-50). One page, no scroll: the patch strip on top, then the selected
// tone's common block next to the three blocks of the selected partial (WG · TVF · TVA).
// Offsets follow the D-50 MIDI implementation, as PicoFaceD5's d5_patch_map.h reads them.
import { useEffect, useRef, useState, type ReactNode } from 'react';
import { api } from '../../api/client';
import type { D50Status } from '../../api/types';
import { useEngine } from '../../store/hooks';
import { notify } from '../../store/notify';
import { ByteField } from './editorFields';

const PATCH = 384;
const toneBase = (t: number) => t * 192;
const CHARSET = ' ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-';
const NOTE = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const noteName = (n: number) => `${NOTE[((n % 12) + 12) % 12]}${Math.floor(n / 12) - 1}`;
const signed = (center: number) => (v: number) => `${v - center > 0 ? '+' : ''}${v - center}`;
const KEY_MODES = ['WHOLE', 'DUAL', 'SPLIT', 'SEPARATE', 'WHOLE-S', 'DUAL-S', 'SPLIT-US', 'SPLIT-LS', 'SEPARATE-S'];
const STRUCTURES = ['S + S', 'S + R(S·S)', 'P + S', 'P + R(P·S)', 'S + R(S·P)', 'P + P', 'P + R(P·P)'];
const KEYF = ['−1', '−1/2', '−1/4', '0', '1/8', '1/4', '3/8', '1/2', '5/8', '3/4', '7/8', '1', '5/4', '3/2', '2', 's1', 's2'];
const LFO_SEL = ['+1', '−1', '+2', '−2', '+3', '−3'];
const LFO_WAVE = ['TRI', 'SAW', 'SQU', 'RND'];
const LFO_SYNC = ['OFF', 'ON', 'KEY'];
const CHORUS = ['Chorus 1', 'Chorus 2', 'Flanger 1', 'Flanger 2', 'Feedback Ch.', 'Tremolo', 'Chorus Trem.', 'Dimension'];
const REVERB = ['Small Hall', 'Medium Hall', 'Large Hall', 'Chapel', 'Box', 'Small Metal Room', 'Small Room', 'Medium Room',
  'Medium Large Room', 'Large Room', 'Single Delay', 'Cross Delay 1', 'Cross Delay 2', 'Cross Delay 3', 'Short Gate', 'Long Gate',
  'Bright Hall', 'Large Cave', 'Steel Pan', 'Delay 1', 'Delay 2', 'Cross Delay 4', 'Cross Delay 5', 'Cross Delay 6', 'Gate Reverb',
  'Reverse Gate 1', 'Reverse Gate 2', 'Slap Back 1', 'Slap Back 2', 'Slap Back 3', 'Twisted Space', 'Space'];
const OUTPUT = ['1 · MIX', '2 · L/U', '3 · L/U REV', '4 · L/U DRY'];
const PORTA = ['UPPER', 'LOWER', 'U + L'];
// PicoFaceD5's frozen sample table (third_party/picofaced5/tools/d5_sample_table.json): labels only.
const PCM = ['Marmba', 'Vibes', 'Xylo1', 'Xylo2', 'Log_Bs', 'Hammer', 'JpnDrm', 'Kalmba', 'Pluck', 'Chink', 'Agogo', '3angle', 'Bells',
  'Nails', 'Pick', 'Lpiano', 'Mpiano', 'Hpiano', 'Harpsi', 'Harp', 'OrgPrc', 'Steel', 'Nylon', 'Eguit1', 'Eguit2', 'Dirt', 'P_Bass', 'Pop',
  'Thump', 'Uprite', 'Clarnt', 'Breath', 'Steam', 'FluteH', 'FluteL', 'Guiro', 'IndFlt', 'Harmo', 'Lips1', 'Lips2', 'Trumpt', 'Bones',
  'Contra', 'Cello', 'VioBow', 'Violns', 'Pizz', 'Drawbr', 'Horgan', 'Lorgan', 'EP_lp1', 'EP_lp2', 'CLAVlp', 'HC_lp', 'EB_lp1', 'AB_lp',
  'EB_lp2', 'EB_lp3', 'EG_lp', 'CELLlp', 'VIOLlp', 'Reedlp', 'SAXlp1', 'SAXlp2', 'Aah_lp', 'Ooh_lp', 'Manlp1', 'Spect1', 'Spect2',
  'Spect3', 'Spect4', 'Spect5', 'Spect6', 'Spect7', 'Manlp2', 'Noise', ...Array.from({ length: 24 }, (_, i) => `Loop${String(i + 1).padStart(2, '0')}`)];
// Bias point: 0..63 reach down from A1..C7, 64..127 reach up (d5_patch_map.h map_partial).
const biasText = (v: number) => `${v < 64 ? '<' : '>'}${noteName(33 + (v & 63))}`;

let statusCache: D50Status | null = null;

function hexToBytes(hex: string | undefined): number[] | null {
  if (!hex || hex.length !== 896) return null;
  return Array.from({ length: 448 }, (_, i) => parseInt(hex.slice(i * 2, i * 2 + 2), 16));
}
const decodeName = (b: number[], off: number, len: number) =>
  b.slice(off, off + len).map(c => CHARSET[c] ?? '?').join('').trimEnd();
/** Structures 1..7: which partial of the pair plays PCM. */
const pcmOf = (structure: number): [boolean, boolean] => {
  const s = structure + 1;
  return [[3, 4, 6, 7].includes(s), [5, 6, 7].includes(s)];
};

function EnumField({ label, value, options, onChange, title }: { label: string; value: number; options: readonly string[]; onChange: (v: number) => void; title?: string }) {
  return (
    <label className="dx7e-field d50e-enum" title={title}>
      <span className="dx7e-field__label">{label}</span>
      <select className="dx7e-field__input" value={Math.min(value, options.length - 1)} aria-label={label} onChange={e => onChange(Number(e.target.value))}>
        {options.map((o, i) => <option key={i} value={i}>{o}</option>)}
      </select>
    </label>
  );
}

function Block({ title, children, className = '', off }: { title: string; children: ReactNode; className?: string; off?: boolean }) {
  return <fieldset className={`group d50e__block ${className}${off ? ' is-off' : ''}`}><legend>{title}</legend>{children}</fieldset>;
}

export function D50Editor({ layer }: { layer: number }) {
  const hex = useEngine(s => (s?.params?.synthLayers?.[layer] as { d50Patch?: string } | undefined)?.d50Patch);
  const [status, setStatus] = useState<D50Status | null>(statusCache);
  const [bytes, setBytes] = useState<number[] | null>(() => hexToBytes(hex));
  const [tone, setTone] = useState(0);
  const [part, setPart] = useState(0);
  const pending = useRef<Record<number, number>>({});
  const timer = useRef<number | null>(null);
  const editing = useRef(0);
  useEffect(() => { if (!statusCache) api.d50Status().then(s => { statusCache = s; setStatus(s); }).catch(() => {}); }, []);
  useEffect(() => { if (Date.now() - editing.current > 600) setBytes(hexToBytes(hex)); }, [hex]);

  const flush = () => {
    timer.current = null;
    const set = pending.current; pending.current = {};
    if (Object.keys(set).length) api.d50Edit(layer, { set }).catch(e => notify(String(e), 'error'));
  };
  const setByte = (off: number, v: number) => {
    editing.current = Date.now();
    setBytes(b => { if (!b) return b; const n = b.slice(); n[off] = v; return n; });
    pending.current[off] = v;
    if (timer.current === null) timer.current = window.setTimeout(flush, 50);
  };
  useEffect(() => () => { if (timer.current !== null) { window.clearTimeout(timer.current); flush(); } }, []);   // eslint-disable-line react-hooks/exhaustive-deps

  if (!bytes) return <p className="hint deck-note">Esta capa no tiene un patch D-50. Cárgalo desde la biblioteca (SYNTH → biblioteca → D-50).</p>;
  const b = bytes;
  const f = (off: number, label: string, max: number, format?: (v: number) => string, title?: string) => (
    <ByteField key={off} label={label} value={b[off]} max={max} onChange={v => setByte(off, v)} format={format} title={title} />
  );
  const e = (off: number, label: string, options: readonly string[], title?: string) => (
    <EnumField key={off} label={label} value={b[off]} options={options} onChange={v => setByte(off, v)} title={title} />
  );

  const keyMode = b[PATCH + 18];
  const lowerOn = keyMode !== 0 && keyMode !== 4;
  const t0 = toneBase(tone), c = t0 + 128, p = t0 + part * 64;
  const pcm = pcmOf(b[c + 10]);
  const isPcm = pcm[part];
  const partOn = b[c + 46] & 3;
  const usesPcm = [0, 1].some(t => (t === 0 || lowerOn) && pcmOf(b[toneBase(t) + 138]).some((x, i) => x && (b[toneBase(t) + 174] & (1 << i))));
  const name = decodeName(b, PATCH, 18);
  const setName = (text: string) => {
    const t = text.padEnd(18, ' ').slice(0, 18);
    for (let i = 0; i < 18; i++) { const k = CHARSET.indexOf(t[i]); setByte(PATCH + i, k < 0 ? 0 : k); }
  };
  const env = (base: number, levels: string[], tMax: number, lFormat?: (v: number) => string, extra?: ReactNode) => (
    <div className="dx7e__eg d50e__eg">
      {Array.from({ length: base === c + 13 ? 4 : 5 }, (_, i) => <ByteField key={`t${i}`} label={`T${i + 1}`} value={b[base + i]} max={tMax} onChange={v => setByte(base + i, v)} />)}
      {levels.map((l, i) => {
        const off = base + (base === c + 13 ? 4 : 5) + i;
        return <ByteField key={l} label={l} value={b[off]} max={l === 'END' && base !== c + 13 ? 1 : 100} onChange={v => setByte(off, v)}
          format={l === 'END' && base !== c + 13 ? (v => (v ? '100' : '0')) : lFormat} />;
      })}
      {extra}
    </div>
  );

  return (
    <div className="d50e">
      {!status?.pcmLoaded && usesPcm && (
        <p className="hint mt32e__warn d50e__warn" role="alert">Este patch usa parciales PCM: sin la ROM de ondas del D-50 (IC30 + IC29 en {status?.folders?.[0] ?? 'roms/d50'}) quedan mudas. Las parciales sintéticas suenan.</p>
      )}
      <div className="d50e__patch" role="group" aria-label="Patch D-50">
        <label className="dx7e-field dx7e-field--name d50e__name"><span className="dx7e-field__label">PATCH</span>
          <input className="dx7e-field__input" maxLength={18} value={name} aria-label="Nombre del patch D-50"
            onChange={ev => setName(ev.target.value.split('').map(ch => (CHARSET.includes(ch) ? ch : ' ')).join(''))} />
        </label>
        {e(PATCH + 18, 'KEY MODE', KEY_MODES)}
        {f(PATCH + 19, 'SPLIT', 60, v => noteName(36 + v), 'Punto de split (C2–C7)')}
        {f(PATCH + 33, 'BAL L/U', 100, v => `${100 - v}:${v}`, 'Balance entre los tonos Lower y Upper')}
        {f(PATCH + 32, 'VOLUMEN', 100)}
        {e(PATCH + 30, 'REVERB', REVERB)}
        {f(PATCH + 31, 'REV BAL', 100)}
        {e(PATCH + 29, 'SALIDA', OUTPUT, 'Output mode: cómo salen los tonos y la reverb')}
        {f(PATCH + 26, 'BENDER', 12, v => `±${v}`)}
        {f(PATCH + 27, 'AT BEND', 24, signed(12), 'Bend por aftertouch (semitonos)')}
        {f(PATCH + 22, 'U SHIFT', 48, signed(24))}
        {f(PATCH + 23, 'L SHIFT', 48, signed(24))}
        {f(PATCH + 24, 'U FINE', 100, signed(50))}
        {f(PATCH + 25, 'L FINE', 100, signed(50))}
        {f(PATCH + 41, 'PORTA', 1, v => (v ? 'ON' : 'OFF'))}
        {f(PATCH + 28, 'P.TIME', 100)}
        {e(PATCH + 20, 'P.MODE', PORTA)}
      </div>

      <div className="d50e__sel">
        <div className="tabs" role="tablist" aria-label="Tono">
          {[0, 1].map(t => (
            <button key={t} type="button" role="tab" aria-selected={tone === t}
              className={`tabs__tab${tone === t ? ' is-active' : ''}${t === 1 && !lowerOn ? ' is-muted' : ''}`}
              onClick={() => setTone(t)}>{t ? 'LOWER' : 'UPPER'} · {decodeName(b, toneBase(t) + 128, 10) || '—'}</button>
          ))}
        </div>
        <div className="tabs" role="tablist" aria-label="Parcial">
          {[0, 1].map(k => (
            <button key={k} type="button" role="tab" aria-selected={part === k}
              className={`tabs__tab${part === k ? ' is-active' : ''}${partOn & (1 << k) ? '' : ' is-muted'}`}
              onClick={() => setPart(k)}>PARCIAL {k + 1} · {pcm[k] ? 'PCM' : 'SYNTH'}</button>
          ))}
        </div>
        <div className="dx7e__ops-mask" role="group" aria-label="Parciales encendidos">
          {[0, 1].map(k => {
            const bit = 1 << k, on = (partOn & bit) !== 0;
            return <button key={k} type="button" className={`dx7e__op-toggle${on ? ' is-on' : ''}`} aria-pressed={on}
              onClick={() => setByte(c + 46, on ? partOn & ~bit : partOn | bit)}>P{k + 1}</button>;
          })}
        </div>
        {tone === 1 && !lowerOn && <span className="hint d50e__note">{KEY_MODES[keyMode]}: el tono Lower no suena</span>}
      </div>

      <div className="d50e__body" key={`${tone}-${part}`}>
        <Block title={`TONO ${tone ? 'LOWER' : 'UPPER'}`} className="d50e__block--tone">
          <div className="dx7e__grid">
            {e(c + 10, 'ESTRUCTURA', STRUCTURES.map((s, i) => `${i + 1} · ${s}`))}
            {f(c + 47, 'BAL P1/P2', 100, v => `${100 - v}:${v}`)}
          </div>
          <span className="d50e__sub">PITCH ENV</span>
          <div className="dx7e__grid">{f(c + 11, 'VEL', 2)}{f(c + 12, 'T.KEY', 4)}</div>
          {env(c + 13, ['L0', 'L1', 'L2', 'SUS', 'END'], 50, signed(50))}
          <span className="d50e__sub">MOD · PITCH LFO</span>
          <div className="dx7e__grid">{f(c + 22, 'LFO DEPTH', 100)}{f(c + 23, 'PALANCA', 100)}{f(c + 24, 'AFTERT.', 100)}</div>
        </Block>
        <Block title="LFO · EQ · CHORUS" className="d50e__block--fx">
          <div className="d50e__lfos" role="group" aria-label="LFOs del tono">
            {[0, 1, 2].map(i => (
              <div key={i} className="d50e__lfo">
                <span className="d50e__lfo-name">LFO {i + 1}</span>
                {e(c + 25 + i * 4, 'ONDA', LFO_WAVE)}{f(c + 26 + i * 4, 'RATE', 100)}{f(c + 27 + i * 4, 'DELAY', 100)}{e(c + 28 + i * 4, 'SYNC', LFO_SYNC)}
              </div>
            ))}
          </div>
          <div className="dx7e__grid">
            {f(c + 37, 'EQ LF', 15)}{f(c + 38, 'EQ LG', 24, signed(12))}{f(c + 39, 'EQ HF', 21)}{f(c + 40, 'EQ HQ', 8)}{f(c + 41, 'EQ HG', 24, signed(12))}
          </div>
          <div className="dx7e__grid">
            {e(c + 42, 'CHORUS', CHORUS)}{f(c + 43, 'RATE', 100)}{f(c + 44, 'DEPTH', 100)}{f(c + 45, 'BAL', 100)}
          </div>
        </Block>
        <Block title={`P${part + 1} · WG`} className="d50e__block--wg">
          <div className="dx7e__grid">
            {f(p + 0, 'COARSE', 72, v => noteName(v + 24))}{f(p + 1, 'FINE', 100, signed(50))}{f(p + 2, 'KEY F.', 16, v => KEYF[v] ?? '')}
            {isPcm ? f(p + 7, 'PCM', 99, v => `${v + 1} ${PCM[v] ?? ''}`) : e(p + 6, 'ONDA', ['SQU', 'SAW'])}
            {!isPcm && f(p + 8, 'PW', 100)}{!isPcm && f(p + 9, 'PW VEL', 14, signed(7))}
            {!isPcm && e(p + 10, 'PW LFO', LFO_SEL)}{!isPcm && f(p + 11, 'PW DEP', 100)}{!isPcm && f(p + 12, 'PW AT', 14, signed(7))}
            {e(p + 3, 'LFO MODE', ['OFF', '(+)', '(−)', 'A&L'])}{e(p + 4, 'P-ENV', ['OFF', '(+)', '(−)'])}{e(p + 5, 'BEND', ['OFF', 'KF', 'NORM'])}
          </div>
        </Block>
        <Block title={`P${part + 1} · TVF${isPcm ? ' (sin efecto en PCM)' : ''}`} className="d50e__block--tvf" off={isPcm}>
          <div className="dx7e__grid">
            {f(p + 13, 'CUTOFF', 100)}{f(p + 14, 'RESO', 30)}{f(p + 15, 'KEY F.', 14, v => KEYF[v] ?? '')}
            {f(p + 16, 'BIAS PT', 127, biasText)}{f(p + 17, 'BIAS LV', 14, signed(7))}{f(p + 18, 'ENV DEP', 100)}
            {f(p + 19, 'VEL', 100)}{f(p + 20, 'D.KEY', 4)}{f(p + 21, 'T.KEY', 4)}
          </div>
          {env(p + 22, ['L1', 'L2', 'L3', 'SUS', 'END'], 100)}
          <div className="dx7e__grid">{e(p + 32, 'LFO', LFO_SEL)}{f(p + 33, 'LFO DEP', 100)}{f(p + 34, 'AT', 14, signed(7))}</div>
        </Block>
        <Block title={`P${part + 1} · TVA`} className="d50e__block--tva">
          <div className="dx7e__grid">
            {f(p + 35, 'NIVEL', 100)}{f(p + 36, 'VEL', 100, signed(50))}{f(p + 37, 'BIAS PT', 127, biasText)}
            {f(p + 38, 'BIAS LV', 12, v => String(v - 12))}{f(p + 49, 'VEL KF', 4)}{f(p + 50, 'T.KEY', 4)}
          </div>
          {env(p + 39, ['L1', 'L2', 'L3', 'SUS', 'END'], 100)}
          <div className="dx7e__grid">{e(p + 51, 'LFO', LFO_SEL)}{f(p + 52, 'LFO DEP', 100)}{f(p + 53, 'AT', 14, signed(7))}</div>
        </Block>
      </div>
    </div>
  );
}
