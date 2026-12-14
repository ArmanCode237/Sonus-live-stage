// v38 MT-32 timbre editor: the 246-byte TIMBRE block (common + 4 LA32 partials) of the
// layer's MT-32 Part 1, edited through POST /api/synth/mt32/edit. Munt (libmt32emu) is not
// modified: the timbre is written to the timbre temporary area, as a sysex editor would.
// D-50 patches load here too: each D-50 tone is an MT-32 timbre.
import { useEffect, useRef, useState } from 'react';
import { api } from '../../api/client';
import type { Mt32Status } from '../../api/types';
import { useEngine } from '../../store/hooks';
import { notify, runAction } from '../../store/notify';
import { KnobView } from '../../ui/Knob';
import { Btn } from '../../ui/controls';
import { ByteField, byteSpec } from './editorFields';

const COMMON = 14;
const PARTIAL = 58;
const STRUCTURES = ['S + S', 'S + R(S·S)', 'P + S', 'P + R(P·S)', 'S + R(S·P)', 'P + P', 'P + R(P·P)',
  'S / S estéreo', 'P / P estéreo', 'R(S·S)', 'R(P·S)', 'R(S·P)', 'R(P·P)'];
const KEYF = ['−1', '−1/2', '−1/4', '0', '1/8', '1/4', '3/8', '1/2', '5/8', '3/4', '7/8', '1', '5/4', '3/2', '2', 's1', 's2'];
const NOTE = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const biasText = (v: number) => `${v < 64 ? '<' : '>'}${NOTE[(v % 64 + 9) % 12]}${Math.floor((v % 64 + 9) / 12) + 1}`;

let statusCache: Mt32Status | null = null;

function hexToBytes(hex: string | undefined): number[] | null {
  if (!hex || hex.length < COMMON * 2 + PARTIAL * 8) return null;
  return Array.from({ length: COMMON + 4 * PARTIAL }, (_, i) => parseInt(hex.slice(i * 2, i * 2 + 2), 16));
}

/** Which partials of a structure are PCM (the 1st or 2nd of the pair). */
function pcmOf(structure: number): [boolean, boolean] {
  const s = structure + 1;
  const p1 = [3, 4, 6, 7, 9, 11, 13].includes(s);
  const p2 = [5, 6, 7, 9, 12, 13].includes(s);
  return [p1, p2];
}

export function Mt32Editor({ layer }: { layer: number }) {
  const hex = useEngine(s => (s?.params?.synthLayers?.[layer] as { mt32Timbre?: string } | undefined)?.mt32Timbre);
  const [status, setStatus] = useState<Mt32Status | null>(statusCache);
  const [bytes, setBytes] = useState<number[] | null>(() => hexToBytes(hex));
  const [part, setPart] = useState(0);
  const pending = useRef<Record<number, number>>({});
  const timer = useRef<number | null>(null);
  const editing = useRef(0);
  useEffect(() => { if (!statusCache) api.mt32Status().then(s => { statusCache = s; setStatus(s); }).catch(() => {}); }, []);
  useEffect(() => { if (Date.now() - editing.current > 600) setBytes(hexToBytes(hex)); }, [hex]);

  const flush = () => {
    timer.current = null;
    const set = pending.current; pending.current = {};
    if (Object.keys(set).length) api.mt32Edit(layer, { set }).catch(e => notify(String(e), 'error'));
  };
  const setByte = (off: number, v: number) => {
    editing.current = Date.now();
    setBytes(b => { if (!b) return b; const n = b.slice(); n[off] = v; return n; });
    pending.current[off] = v;
    if (timer.current === null) timer.current = window.setTimeout(flush, 50);
  };
  useEffect(() => () => { if (timer.current !== null) { window.clearTimeout(timer.current); flush(); } }, []);   // eslint-disable-line react-hooks/exhaustive-deps

  const start = (init: 'rom' | 'saw') => void runAction(() => api.mt32Edit(layer, { init }),
    init === 'rom' ? 'Timbre de la ROM listo para editar' : 'Timbre INIT SAW');
  const revert = () => void runAction(() => api.mt32Edit(layer, { revert: true }), 'Timbre de la ROM restaurado');

  const warning = status && !status.loaded && (
    <p className="hint mt32e__warn" role="alert">
      Sin ROMs del MT-32 esta capa no suena: copia tus volcados (MT32_CONTROL.ROM y MT32_PCM.ROM) en {status.folders?.[0] ?? 'roms/mt32'} y
      reinicia la app. El timbre se puede editar y guardar igualmente.
    </p>
  );

  if (!bytes) {
    return (
      <div className="mt32e">
        {warning}
        <p className="hint deck-note">La capa usa un timbre de la ROM del MT-32. Para editarlo, cópialo a un timbre propio
          (se guarda con el patch) o empieza desde un timbre básico.</p>
        <div className="mt32e__actions">
          <Btn small onClick={() => start('rom')} disabled={!status?.loaded} title="Copia el timbre ROM del programa actual">EDITAR ESTE TIMBRE</Btn>
          <Btn small plain onClick={() => start('saw')}>EMPEZAR DESDE INIT SAW</Btn>
        </div>
      </div>
    );
  }

  const b = bytes;
  const knob = (off: number, label: string, max: number, opts: { format?: (v: number) => string; title?: string } = {}) => (
    <KnobView key={off} label={label} size="sm" value={b[off]} spec={byteSpec(`mt32-${off}`, max)} title={opts.title}
      format={opts.format} onChange={v => setByte(off, Math.round(v))} />
  );
  const field = (off: number, label: string, max: number, format?: (v: number) => string, title?: string) => (
    <ByteField key={off} label={label} value={b[off]} max={max} onChange={v => setByte(off, v)} format={format} title={title} />
  );
  const name = String.fromCharCode(...b.slice(0, 10));
  const mute = b[12] & 15;
  const pcm = [...pcmOf(b[10]), ...pcmOf(b[11])];
  const o = COMMON + part * PARTIAL;
  const isPcm = pcm[part];
  const signed = (center: number) => (v: number) => `${v - center > 0 ? '+' : ''}${v - center}`;

  return (
    <div className="mt32e">
      {warning}
      <div className="dx7e__global">
        <label className="dx7e-field dx7e-field--name"><span className="dx7e-field__label">NOMBRE</span>
          <input className="dx7e-field__input" maxLength={10} value={name.trimEnd()} aria-label="Nombre del timbre MT-32"
            onChange={e => { const t = e.target.value.replace(/[^\x20-\x7e]/g, '').padEnd(10, ' ').slice(0, 10); for (let i = 0; i < 10; i++) setByte(i, t.charCodeAt(i)); }} />
        </label>
        <label className="field"><span className="field__label">ESTRUCTURA 1·2</span>
          <select className="select" value={b[10]} onChange={e => setByte(10, Number(e.target.value))} aria-label="Estructura parciales 1 y 2">
            {STRUCTURES.map((s, i) => <option key={i} value={i}>{i + 1} · {s}</option>)}
          </select>
        </label>
        <label className="field"><span className="field__label">ESTRUCTURA 3·4</span>
          <select className="select" value={b[11]} onChange={e => setByte(11, Number(e.target.value))} aria-label="Estructura parciales 3 y 4">
            {STRUCTURES.map((s, i) => <option key={i} value={i}>{i + 1} · {s}</option>)}
          </select>
        </label>
        {field(13, 'ENV MODE', 1, v => (v ? 'SIN SUSTAIN' : 'NORMAL'))}
        <div className="dx7e__ops-mask" role="group" aria-label="Parciales encendidos">
          {[0, 1, 2, 3].map(p => {
            const bit = 1 << p, on = (mute & bit) !== 0;
            return <button key={p} type="button" className={`dx7e__op-toggle${on ? ' is-on' : ''}`} aria-pressed={on}
              onClick={() => setByte(12, on ? mute & ~bit : mute | bit)}>P{p + 1}</button>;
          })}
        </div>
        <div className="mt32e__actions">
          <Btn small plain onClick={() => start('rom')} disabled={!status?.loaded} title="Reemplaza el timbre editado por el de la ROM del programa">COPIAR DE ROM</Btn>
          <Btn small plain onClick={revert} title="Deja de usar el timbre editado y vuelve al timbre ROM del programa">VOLVER A ROM</Btn>
        </div>
      </div>

      <div className="tabs mt32e__parts" role="tablist" aria-label="Parcial">
        {[0, 1, 2, 3].map(p => (
          <button key={p} type="button" role="tab" aria-selected={part === p} className={`tabs__tab${part === p ? ' is-active' : ''}${(mute & (1 << p)) ? '' : ' is-muted'}`}
            onClick={() => setPart(p)}>PARCIAL {p + 1} · {pcm[p] ? 'PCM' : 'SYNTH'}</button>
        ))}
      </div>

      <div className="dx7e__ops mt32e__partial" key={part}>
        <fieldset className="group"><legend>WG · OSCILADOR</legend>
          <div className="knobs">
            {knob(o + 0, 'COARSE', 96, { format: v => `${NOTE[v % 12]}${Math.floor(v / 12) + 1}` })}
            {knob(o + 1, 'FINE', 100, { format: signed(50) })}
            {isPcm ? knob(o + 5, 'PCM', 127, { format: v => String(v + 1) }) : knob(o + 6, 'PW', 100)}
          </div>
          <div className="dx7e__grid">
            {field(o + 4, isPcm ? 'BANCO' : 'ONDA', 3, v => (isPcm ? `PCM ${(v >> 1) + 1}` : v & 1 ? 'SAW' : 'SQU'))}
            {field(o + 2, 'KEY F.', 16, v => KEYF[v] ?? '')}
            {field(o + 3, 'BENDER', 1, v => (v ? 'ON' : 'OFF'))}
            {!isPcm && field(o + 7, 'PW VEL', 14, signed(7))}
          </div>
        </fieldset>
        <fieldset className="group"><legend>PITCH ENV · LFO</legend>
          <div className="dx7e__grid">
            {field(o + 8, 'DEPTH', 10)}{field(o + 9, 'VEL', 100)}{field(o + 10, 'T.KEY', 4)}
          </div>
          <div className="dx7e__eg" aria-label="Envolvente de pitch">
            {[0, 1, 2, 3].map(i => <ByteField key={`t${i}`} label={`T${i + 1}`} value={b[o + 11 + i]} max={100} onChange={v => setByte(o + 11 + i, v)} />)}
            {['L0', 'L1', 'L2', 'SUS'].map((l, i) => <ByteField key={l} label={l} value={b[o + 15 + i]} max={100} onChange={v => setByte(o + 15 + i, v)} format={signed(50)} />)}
          </div>
          <div className="dx7e__grid">
            {field(o + 19, 'END', 100, signed(50))}{field(o + 20, 'LFO RATE', 100)}{field(o + 21, 'LFO DEPTH', 100)}{field(o + 22, 'MOD SENS', 100, undefined, 'Sensibilidad a la rueda de modulación')}
          </div>
        </fieldset>
        <fieldset className={`group${isPcm ? ' is-off' : ''}`}><legend>TVF · FILTRO{isPcm ? ' (sin efecto en PCM)' : ''}</legend>
          <div className="knobs">
            {knob(o + 23, 'CUTOFF', 100)}{knob(o + 24, 'RESO', 30)}{knob(o + 28, 'ENV DEPTH', 100)}
          </div>
          <div className="dx7e__grid">
            {field(o + 25, 'KEY F.', 14, v => KEYF[v] ?? '')}{field(o + 26, 'BIAS PT', 127, biasText)}{field(o + 27, 'BIAS LV', 14, signed(7))}
            {field(o + 29, 'VEL', 100)}{field(o + 30, 'D.KEY', 4)}{field(o + 31, 'T.KEY', 4)}
          </div>
          <div className="dx7e__eg mt32e__eg5" aria-label="Envolvente TVF">
            {[0, 1, 2, 3, 4].map(i => <ByteField key={`t${i}`} label={`T${i + 1}`} value={b[o + 32 + i]} max={100} onChange={v => setByte(o + 32 + i, v)} />)}
            {['L1', 'L2', 'L3', 'SUS'].map((l, i) => <ByteField key={l} label={l} value={b[o + 37 + i]} max={100} onChange={v => setByte(o + 37 + i, v)} />)}
          </div>
        </fieldset>
        <fieldset className="group"><legend>TVA · AMPLIFICADOR</legend>
          <div className="knobs">
            {knob(o + 41, 'NIVEL', 100)}{knob(o + 42, 'VEL', 100)}
          </div>
          <div className="dx7e__grid">
            {field(o + 43, 'BIAS1 PT', 127, biasText)}{field(o + 44, 'BIAS1 LV', 12, v => String(v - 12))}
            {field(o + 45, 'BIAS2 PT', 127, biasText)}{field(o + 46, 'BIAS2 LV', 12, v => String(v - 12))}
            {field(o + 47, 'T.KEY', 4)}{field(o + 48, 'T.VEL', 4)}
          </div>
          <div className="dx7e__eg mt32e__eg5" aria-label="Envolvente TVA">
            {[0, 1, 2, 3, 4].map(i => <ByteField key={`t${i}`} label={`T${i + 1}`} value={b[o + 49 + i]} max={100} onChange={v => setByte(o + 49 + i, v)} />)}
            {['L1', 'L2', 'L3', 'SUS'].map((l, i) => <ByteField key={l} label={l} value={b[o + 54 + i]} max={100} onChange={v => setByte(o + 54 + i, v)} />)}
          </div>
        </fieldset>
      </div>
      <p className="hint">Timbre MT-32 completo (LA32 emulado por Munt, sin modificar). Los cambios suenan al instante y se guardan con el patch (GUARDAR).</p>
    </div>
  );
}
