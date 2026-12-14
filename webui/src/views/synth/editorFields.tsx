// v38 shared pieces of the DX7 and MT-32 voice editors.
import type { ParamSpec } from '../../params/spec';

/** Integer knob spec for a voice byte (0..max). */
export const byteSpec = (id: string, max: number, min = 0): ParamSpec => ({ id, min, max, unit: 'int', log: false, step: 1, defaultValue: min });

/** A compact numeric field (wheel and arrows step it). */
export function ByteField({ label, value, max, min = 0, onChange, title, format }: {
  label: string; value: number; max: number; min?: number; onChange: (v: number) => void; title?: string; format?: (v: number) => string;
}) {
  return (
    <label className="dx7e-field" title={title}>
      <span className="dx7e-field__label">{label}</span>
      <input className="dx7e-field__input" type="number" min={min} max={max} value={value} aria-label={label}
        onChange={e => { const v = Number(e.target.value); if (Number.isFinite(v)) onChange(Math.max(min, Math.min(max, Math.round(v)))); }}
        onWheel={e => { if (document.activeElement !== e.currentTarget) return; e.preventDefault(); onChange(Math.max(min, Math.min(max, value + (e.deltaY < 0 ? 1 : -1)))); }} />
      {format && <span className="dx7e-field__text">{format(value)}</span>}
    </label>
  );
}
