// v38 DX7 voice editor: every parameter of the layer's DX7 voice (VCED, 155 bytes + the
// operator on/off mask), edited through POST /api/synth/dx7/edit. The voice is played
// by msfa (Dexed's engine), which is not modified: the editor only changes voice data.
import { useEffect, useRef, useState } from 'react';
import { api } from '../../api/client';
import { useEngine } from '../../store/hooks';
import { notify } from '../../store/notify';
import { KnobView } from '../../ui/Knob';
import { ByteField, byteSpec as spec } from './editorFields';

const OP_BYTES = 21;
/** VCED offset of a byte of operator n (1-6): the voice stores OP6 first. */
const opBase = (op: number) => (6 - op) * OP_BYTES;
const LFO_WAVES = ['TRIÁNGULO', 'SAW ↓', 'SAW ↑', 'CUADRADA', 'SENO', 'S&H'];
const CURVES = ['−LIN', '−EXP', '+EXP', '+LIN'];
const NOTE = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];


function hexToBytes(hex: string | undefined): number[] | null {
  if (!hex || hex.length < 312) return null;
  return Array.from({ length: 156 }, (_, i) => parseInt(hex.slice(i * 2, i * 2 + 2), 16));
}

/** Frequency readout of an operator (ratio ×n.nn or fixed Hz), as on the DX7. */
function freqText(b: number[], op: number): string {
  const o = opBase(op);
  const fixed = b[o + 17] === 1, coarse = b[o + 18], fine = b[o + 19];
  if (fixed) {
    const hz = 10 ** (coarse % 4) * Math.exp(Math.log(10) * fine / 100);
    return hz >= 1000 ? `${(hz / 1000).toFixed(2)} kHz` : `${hz.toFixed(hz < 10 ? 3 : 1)} Hz`;
  }
  const r = (coarse === 0 ? .5 : coarse) * (1 + fine / 100);
  return `×${r.toFixed(2)}`;
}

export function Dx7Editor({ layer }: { layer: number }) {
  const hex = useEngine(s => (s?.params?.synthLayers?.[layer] as { dx7Voice?: string } | undefined)?.dx7Voice);
  const [bytes, setBytes] = useState<number[] | null>(() => hexToBytes(hex));
  const pending = useRef<Record<number, number>>({});
  const timer = useRef<number | null>(null);
  const editing = useRef(0);
  useEffect(() => { if (Date.now() - editing.current > 600) setBytes(hexToBytes(hex)); }, [hex]);

  const flush = () => {
    timer.current = null;
    const set = pending.current; pending.current = {};
    if (Object.keys(set).length) api.dx7Edit(layer, set).catch(e => notify(String(e), 'error'));
  };
  const setByte = (off: number, v: number) => {
    editing.current = Date.now();
    setBytes(b => { if (!b) return b; const n = b.slice(); n[off] = v; return n; });
    pending.current[off] = v;
    if (timer.current === null) timer.current = window.setTimeout(flush, 50);
  };
  useEffect(() => () => { if (timer.current !== null) { window.clearTimeout(timer.current); flush(); } }, []);   // eslint-disable-line react-hooks/exhaustive-deps

  if (!bytes) return <p className="hint deck-note">Elige una voz DX7 (FUENTE → navegador) para editarla.</p>;
  const b = bytes;
  const knob = (off: number, label: string, max: number, opts: { min?: number; format?: (v: number) => string; title?: string } = {}) => (
    <KnobView key={off} label={label} size="sm" value={b[off]} spec={spec(`dx7-${off}`, max, opts.min ?? 0)} title={opts.title}
      format={opts.format} onChange={v => setByte(off, Math.round(v))} />
  );
  const name = String.fromCharCode(...b.slice(145, 155));
  const mask = b[155] & 63;

  return (
    <div className="dx7e">
      <div className="dx7e__global">
        <label className="dx7e-field dx7e-field--name"><span className="dx7e-field__label">NOMBRE</span>
          <input className="dx7e-field__input" maxLength={10} value={name.trimEnd()} aria-label="Nombre de la voz DX7"
            onChange={e => { const t = e.target.value.replace(/[^\x20-\x7e]/g, '').padEnd(10, ' ').slice(0, 10); for (let i = 0; i < 10; i++) setByte(145 + i, t.charCodeAt(i)); }} />
        </label>
        <div className="knobs">
          {knob(134, 'ALGORITMO', 31, { format: v => String(v + 1) })}
          {knob(135, 'FEEDBACK', 7)}
          {knob(144, 'TRANSPOSE', 48, { format: v => `${NOTE[v % 12]}${Math.floor(v / 12) + 1}` })}
          {knob(143, 'PITCH MOD', 7, { title: 'Sensibilidad de modulación de pitch (LFO)' })}
        </div>
        <ByteField label="OSC SYNC" value={b[136]} max={1} onChange={v => setByte(136, v)} format={v => (v ? 'ON' : 'OFF')} />
        <div className="dx7e__ops-mask" role="group" aria-label="Operadores encendidos">
          {[1, 2, 3, 4, 5, 6].map(op => {
            const bit = 1 << (6 - op), on = (mask & bit) !== 0;
            return <button key={op} type="button" className={`dx7e__op-toggle${on ? ' is-on' : ''}`} aria-pressed={on}
              onClick={() => setByte(155, on ? mask & ~bit : mask | bit)}>OP{op}</button>;
          })}
        </div>
      </div>

      <div className="dx7e__ops">
        {[1, 2, 3, 4, 5, 6].map(op => {
          const o = opBase(op);
          const on = (mask & (1 << (6 - op))) !== 0;
          return (
            <fieldset key={op} className={`group dx7e__op${on ? '' : ' is-off'}`}><legend>OP {op} · {freqText(b, op)}</legend>
              <div className="knobs">
                {knob(o + 16, 'NIVEL', 99)}
                {knob(o + 18, 'COARSE', 31)}
                {knob(o + 19, 'FINE', 99)}
                {knob(o + 20, 'DETUNE', 14, { format: v => `${v - 7 > 0 ? '+' : ''}${v - 7}` })}
              </div>
              <div className="dx7e__grid">
                <ByteField label="MODO" value={b[o + 17]} max={1} onChange={v => setByte(o + 17, v)} format={v => (v ? 'FIJO' : 'RATIO')} />
                <ByteField label="VEL" value={b[o + 15]} max={7} onChange={v => setByte(o + 15, v)} title="Sensibilidad a velocidad" />
                <ByteField label="AMS" value={b[o + 14]} max={3} onChange={v => setByte(o + 14, v)} title="Sensibilidad a modulación de amplitud" />
                <ByteField label="R.SCALE" value={b[o + 13]} max={7} onChange={v => setByte(o + 13, v)} title="Escalado de velocidad de la envolvente por tecla" />
              </div>
              <div className="dx7e__eg" aria-label={`Envolvente OP ${op}`}>
                {[0, 1, 2, 3].map(i => <ByteField key={`r${i}`} label={`R${i + 1}`} value={b[o + i]} max={99} onChange={v => setByte(o + i, v)} />)}
                {[0, 1, 2, 3].map(i => <ByteField key={`l${i}`} label={`L${i + 1}`} value={b[o + 4 + i]} max={99} onChange={v => setByte(o + 4 + i, v)} />)}
              </div>
              <div className="dx7e__grid">
                <ByteField label="BREAK" value={b[o + 8]} max={99} onChange={v => setByte(o + 8, v)} format={v => `${NOTE[(v + 9) % 12]}${Math.floor((v + 9) / 12) - 1}`} title="Punto de corte del escalado de nivel" />
                <ByteField label="L.DEPTH" value={b[o + 9]} max={99} onChange={v => setByte(o + 9, v)} />
                <ByteField label="R.DEPTH" value={b[o + 10]} max={99} onChange={v => setByte(o + 10, v)} />
                <ByteField label="L.CURVE" value={b[o + 11]} max={3} onChange={v => setByte(o + 11, v)} format={v => CURVES[v]} />
                <ByteField label="R.CURVE" value={b[o + 12]} max={3} onChange={v => setByte(o + 12, v)} format={v => CURVES[v]} />
              </div>
            </fieldset>
          );
        })}
      </div>

      <div className="dx7e__bottom">
        <fieldset className="group"><legend>PITCH EG</legend>
          <div className="dx7e__eg">
            {[0, 1, 2, 3].map(i => <ByteField key={`pr${i}`} label={`R${i + 1}`} value={b[126 + i]} max={99} onChange={v => setByte(126 + i, v)} />)}
            {[0, 1, 2, 3].map(i => <ByteField key={`pl${i}`} label={`L${i + 1}`} value={b[130 + i]} max={99} onChange={v => setByte(130 + i, v)} />)}
          </div>
        </fieldset>
        <fieldset className="group"><legend>LFO</legend>
          <div className="knobs">
            {knob(137, 'SPEED', 99)}{knob(138, 'DELAY', 99)}{knob(139, 'PMD', 99)}{knob(140, 'AMD', 99)}
          </div>
          <div className="dx7e__grid">
            <ByteField label="ONDA" value={b[142]} max={5} onChange={v => setByte(142, v)} format={v => LFO_WAVES[v]} />
            <ByteField label="KEY SYNC" value={b[141]} max={1} onChange={v => setByte(141, v)} format={v => (v ? 'ON' : 'OFF')} />
          </div>
        </fieldset>
        <p className="hint">Edición completa de la voz DX7 (msfa, el motor de Dexed, sin modificar). Los cambios suenan al instante y se guardan con el patch (GUARDAR).</p>
      </div>
    </div>
  );
}
