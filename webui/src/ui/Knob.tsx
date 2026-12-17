// Rotary control. One component for every knob in the app.
//   drag vertically · wheel · arrows (±1 unit) · PgUp/PgDn (±10) · Home/End · double-click = default
//   Shift = fine (the readout's last digit) · click the readout / Enter / F2 = type a value
// v36: drag, wheel and keys land on whole units of the readout (1 ct, 1 dB, 1 %, 1 ms…).
import { memo, useCallback, useId, useRef, useState } from 'react';
import { formatValue, fromNorm, quantize, stepValue, toNorm, type ParamSpec } from '../params/spec';
import { ValueReadout } from './ValueReadout';
import { useMapAttrs, type MapAttrs } from '../store/mappings';
import { useParam } from '../store/hooks';
import { MOD_DRAG_TYPE, connectMod, modSource, modTarget, setModDragging, useModConnections, useModDragging } from '../store/modMatrix';

/** Modulation arcs drawn outside the LED ring: from the knob value to knob + amount. */
export interface KnobMod { amount: number; bipolar: boolean; color: string }
const arcPoint = (t: number, r: number) => {
  const rad = ((-135 + Math.min(1, Math.max(0, t)) * 270) * Math.PI) / 180;
  return `${(40 + Math.sin(rad) * r).toFixed(2)} ${(40 - Math.cos(rad) * r).toFixed(2)}`;
};
const arcPath = (a: number, b: number, r: number) => {
  const lo = Math.min(1, Math.max(0, Math.min(a, b))), hi = Math.min(1, Math.max(0, Math.max(a, b)));
  if (hi - lo < 0.004) return '';
  return `M${arcPoint(lo, r)}A${r} ${r} 0 ${(hi - lo) * 270 > 180 ? 1 : 0} 1 ${arcPoint(hi, r)}`;
};

/** Shared knob finish (metal rim, rubber skirt, convex cap), defined once per document and
 *  referenced from CSS as url(#knob-…): the same materials as the hardware buttons. */
export function KnobDefs() {
  return (
    <svg className="knob-defs" width="0" height="0" aria-hidden="true" focusable="false">
      <defs>
        <linearGradient id="knob-rim" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor="#c9d2d7" /><stop offset=".18" stopColor="#7d8a92" />
          <stop offset=".55" stopColor="#2c3439" /><stop offset=".85" stopColor="#14191c" /><stop offset="1" stopColor="#5f6d75" />
        </linearGradient>
        <radialGradient id="knob-skirt" cx=".5" cy=".42" r=".6">
          <stop offset="0" stopColor="#2a3035" /><stop offset=".7" stopColor="#111518" /><stop offset="1" stopColor="#050708" />
        </radialGradient>
        <linearGradient id="knob-cap" x1=".2" y1="0" x2=".8" y2="1">
          <stop offset="0" stopColor="#5a656b" /><stop offset=".16" stopColor="#2a3238" />
          <stop offset=".55" stopColor="#12171a" /><stop offset=".9" stopColor="#07090a" /><stop offset="1" stopColor="#1b232a" />
        </linearGradient>
        {/* v49 machined finish: body (skirt), face (cap) and a top-lit bevel on the body edge. */}
        <linearGradient id="knob-body" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor="#3a4550" /><stop offset=".5" stopColor="#1c232a" /><stop offset="1" stopColor="#0c1014" />
        </linearGradient>
        <linearGradient id="knob-edge" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor="#8c9aa6" /><stop offset=".45" stopColor="#2a333b" /><stop offset="1" stopColor="#05070a" />
        </linearGradient>
        <radialGradient id="knob-face" cx=".5" cy=".32" r=".75">
          <stop offset="0" stopColor="#3b4651" /><stop offset=".6" stopColor="#222a32" /><stop offset="1" stopColor="#151b21" />
        </radialGradient>
        {/* v50 brushed-metal cap (light aluminium, like the caps of a hardware synth). */}
        <radialGradient id="knob-metal" cx=".42" cy=".3" r=".8">
          <stop offset="0" stopColor="#f4f6f8" /><stop offset=".45" stopColor="#c9cfd5" /><stop offset=".8" stopColor="#959ea6" /><stop offset="1" stopColor="#6f7880" />
        </radialGradient>
        <radialGradient id="knob-sheen" cx=".36" cy=".26" r=".55">
          <stop offset="0" stopColor="#ffffff" stopOpacity=".34" /><stop offset=".45" stopColor="#ffffff" stopOpacity=".07" />
          <stop offset="1" stopColor="#ffffff" stopOpacity="0" />
        </radialGradient>
        {/* v56 VINTAGE (SETTINGS › ESTILO DE INTERFAZ): ribbed black knob and metal encoder. */}
        <linearGradient id="knob-v-rim" x1="0" y1="0" x2=".8" y2="1">
          <stop offset="0" stopColor="#7a7b78" /><stop offset=".36" stopColor="#343633" /><stop offset="1" stopColor="#080909" />
        </linearGradient>
        <linearGradient id="knob-v-face" x1="0" y1="0" x2=".2" y2="1">
          <stop offset="0" stopColor="#454745" /><stop offset=".48" stopColor="#252624" /><stop offset="1" stopColor="#111211" />
        </linearGradient>
        <radialGradient id="knob-v-shade">
          <stop offset=".6" stopColor="#ffffff" stopOpacity="0" /><stop offset="1" stopColor="#000000" stopOpacity=".6" />
        </radialGradient>
        <linearGradient id="knob-v-metal" x1="0" y1="0" x2="1" y2="1">
          <stop offset="0" stopColor="#c5c0b5" /><stop offset=".25" stopColor="#6a6964" /><stop offset=".55" stopColor="#e1d9c7" />
          <stop offset=".78" stopColor="#5d5d59" /><stop offset="1" stopColor="#aaa69b" />
        </linearGradient>
      </defs>
    </svg>
  );
}

// LED dot ring: 15 dots from -135° to +135°, like a hardware encoder ring.
const DOTS = Array.from({ length: 15 }, (_, i) => {
  const t = i / 14;
  const rad = ((-135 + t * 270) * Math.PI) / 180;
  return { t, x: 40 + Math.sin(rad) * 35, y: 40 - Math.cos(rad) * 35 };
});
// v50 LED segment ring (hardware encoder): 21 radial segments from -135° to +135°.
const SEGS = Array.from({ length: 21 }, (_, i) => {
  const t = i / 20;
  const rad = ((-135 + t * 270) * Math.PI) / 180;
  const sx = Math.sin(rad), cy = Math.cos(rad);
  return { t, d: `M${(40 + sx * 30.6).toFixed(2)} ${(40 - cy * 30.6).toFixed(2)}L${(40 + sx * 36.4).toFixed(2)} ${(40 - cy * 36.4).toFixed(2)}` };
});
// Knurled skirt: 32 short grip lines between the face (r 21) and the body edge (r 26.5).
const GRIP = Array.from({ length: 32 }, (_, i) => {
  const rad = (i / 32) * Math.PI * 2;
  return `M${(40 + Math.sin(rad) * 22.6).toFixed(2)} ${(40 - Math.cos(rad) * 22.6).toFixed(2)}L${(40 + Math.sin(rad) * 25.8).toFixed(2)} ${(40 - Math.cos(rad) * 25.8).toFixed(2)}`;
}).join('');
// v49 printed scale: 11 ticks from -135° to +135° between the body and the value arc;
// the two ends and the centre are longer (instrument panel legend).
const SCALE = Array.from({ length: 11 }, (_, i) => {
  const rad = ((-135 + (i / 10) * 270) * Math.PI) / 180;
  const major = i === 0 || i === 5 || i === 10;
  const r0 = major ? 27.6 : 28.4, r1 = 30.4;
  return `M${(40 + Math.sin(rad) * r0).toFixed(2)} ${(40 - Math.cos(rad) * r0).toFixed(2)}L${(40 + Math.sin(rad) * r1).toFixed(2)} ${(40 - Math.cos(rad) * r1).toFixed(2)}`;
}).join('');

export interface KnobViewProps {
  /** data-param / badge attributes for MIDI-OSC mapping (see store/mappings). */
  mapAttrs?: MapAttrs;
  label: string;
  value: number | undefined;
  spec: ParamSpec | undefined;
  onChange: (value: number) => void;
  size?: 'sm' | 'md' | 'lg';
  /** Custom readout (defaults to the spec formatter). */
  format?: (value: number) => string;
  disabled?: boolean;
  title?: string;
  /** v32.3 modulation connections on this knob (rings) and drop-target state. */
  mods?: KnobMod[];
  modDrop?: 'ok' | 'voice-only' | null;
  onModDrop?: (source: number) => void;
}

export const KnobView = memo(function KnobView({ label, value, spec, onChange, size = 'md', format, disabled, title, mapAttrs, mods, modDrop, onModDrop }: KnobViewProps) {
  const labelId = useId();
  const drag = useRef<{ y: number; norm: number } | null>(null);
  const [editing, setEditing] = useState(false);
  const ready = spec !== undefined && value !== undefined;
  const norm = ready ? toNorm(spec, value) : 0;
  const origin = ready && spec.min < 0 && spec.max > 0 && !spec.log ? toNorm(spec, 0) : 0;
  const a = Math.min(origin, norm), b = Math.max(origin, norm);
  const text = !ready ? '—' : format ? format(value) : formatValue(spec, value);

  const commitNorm = useCallback((n: number, fine = false) => {
    if (!spec) return;
    const next = quantize(spec, fromNorm(spec, n), fine);
    if (next !== value) onChange(next);
  }, [spec, onChange, value]);

  const onPointerDown = (e: React.PointerEvent<SVGSVGElement>) => {
    if (!ready || disabled || e.button !== 0) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    drag.current = { y: e.clientY, norm };
  };
  const onPointerMove = (e: React.PointerEvent<SVGSVGElement>) => {
    const d = drag.current;
    if (!d) return;
    const range = e.shiftKey ? 900 : 180;
    const next = Math.min(1, Math.max(0, d.norm + (d.y - e.clientY) / range));
    d.norm = next; d.y = e.clientY;
    commitNorm(next, e.shiftKey);
  };
  const endDrag = () => { drag.current = null; };
  // Keys: exactly ±1 grid unit (Shift: ±1 readout digit), PgUp/PgDn ±10.
  const nudge = (steps: number, fine: boolean) => {
    if (!ready || disabled) return;
    const next = stepValue(spec, value, steps, fine);
    if (next !== value) onChange(next);
  };
  // Wheel: ~1 % of the travel per notch (log ranges stay usable), never less than one unit.
  const onWheel = (e: React.WheelEvent) => {
    if (!ready || disabled) return;
    const dir = e.deltaY < 0 ? 1 : -1;
    const next = quantize(spec, fromNorm(spec, norm + dir * (e.shiftKey ? 0.002 : 0.01)), e.shiftKey);
    if (next !== value) onChange(next); else nudge(dir, e.shiftKey);
  };
  const onKeyDown = (e: React.KeyboardEvent) => {
    if ((e.key === 'Enter' || e.key === 'F2') && ready && !disabled) { e.preventDefault(); setEditing(true); return; }
    const map: Record<string, number> = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10 };
    if (e.key in map) { e.preventDefault(); nudge(map[e.key], e.shiftKey); }
    if (e.key === 'Home' && spec) { e.preventDefault(); onChange(spec.min); }
    if (e.key === 'End' && spec) { e.preventDefault(); onChange(spec.max); }
  };
  const reset = () => { if (ready && !disabled) onChange(spec.defaultValue); };

  return (
    <div className={`knob knob--${size}${disabled ? ' is-disabled' : ''}${modDrop ? ` is-mod-${modDrop}` : ''}${mods?.length ? ' has-mods' : ''}`} title={title} {...mapAttrs}
      onDragOver={onModDrop && modDrop === 'ok' ? e => { if (e.dataTransfer.types.includes(MOD_DRAG_TYPE)) { e.preventDefault(); e.dataTransfer.dropEffect = 'link'; } } : undefined}
      onDrop={onModDrop && modDrop === 'ok' ? e => { const s = e.dataTransfer.getData(MOD_DRAG_TYPE); if (s !== '') { e.preventDefault(); setModDragging(null); onModDrop(Number(s)); } } : undefined}>
      <svg
        className="knob__svg" viewBox="0 0 80 80" role="slider" tabIndex={disabled ? -1 : 0}
        aria-labelledby={labelId} aria-valuemin={spec?.min} aria-valuemax={spec?.max}
        aria-valuenow={value} aria-valuetext={text} aria-disabled={disabled || !ready}
        onPointerDown={onPointerDown} onPointerMove={onPointerMove} onPointerUp={endDrag}
        onPointerCancel={endDrag} onLostPointerCapture={endDrag}
        onWheel={onWheel} onKeyDown={onKeyDown} onDoubleClick={reset}
      >
        {/* v41 continuous arc (track + value from its origin). Hidden by default; the SYNTH page
            shows it instead of the LED dots (styles/synth-workspace.css). Purely visual. */}
        <path className="knob__track" d={arcPath(0, 1, 34)} />
        {ready && <path className="knob__halo" d={arcPath(a, b, 34)} />}
        {ready && <path className="knob__arc" d={arcPath(a, b, 34)} />}
        <path className="knob__scale" d={SCALE} />
        <g className="knob__segs">
          {SEGS.map(g => {
            const lit = ready && g.t >= a - 0.026 && g.t <= b + 0.026 && (b - a > 0.001 || Math.abs(g.t - origin) < 0.026);
            return <path key={g.t} className={lit ? 'knob__seg is-lit' : 'knob__seg'} d={g.d} />;
          })}
        </g>
        <g className="knob__ring">
          {DOTS.map(d => {
            const lit = ready && d.t >= a - 0.035 && d.t <= b + 0.035 && (b - a > 0.001 || Math.abs(d.t - origin) < 0.035);
            return <circle key={d.t} className={lit ? 'knob__dot is-lit' : 'knob__dot'} cx={d.x} cy={d.y} r="2.6" />;
          })}
        </g>
        {ready && mods?.map((m, i) => {
          const d = arcPath(m.bipolar ? norm - m.amount : norm, norm + m.amount, 38.6 - i * 0.0);
          return d ? <path key={i} className="knob__mod" d={d} style={{ stroke: m.color }} /> : null;
        })}
        <circle className="knob__rim" cx="40" cy="40" r="29.4" />
        <circle className="knob__skirt" cx="40" cy="40" r="26.5" />
        <path className="knob__grip" d={GRIP} />
        <circle className="knob__cap" cx="40" cy="40" r="21" />
        <circle className="knob__sheen" cx="40" cy="40" r="20.4" />
        <circle className="knob__metal" cx="40" cy="40" r="18.2" />
        <g transform={`rotate(${-135 + norm * 270} 40 40)`}>
          <line className="knob__pointer" x1="40" y1="31" x2="40" y2="20.5" />
          <line className="knob__notch" x1="40" y1="34" x2="40" y2="22.6" />
        </g>
      </svg>
      <span className="knob__label" id={labelId}>{label}</span>
      <ValueReadout className="knob__value" label={label} text={text} spec={spec} value={value} format={format}
        onCommit={onChange} disabled={disabled} editing={editing} setEditing={setEditing} />
    </div>
  );
});

export interface ParamKnobProps extends Omit<KnobViewProps, 'value' | 'spec' | 'onChange'> { id: string }

/** Knob bound to an engine parameter ID. */
export function ParamKnob({ id, ...rest }: ParamKnobProps) {
  const { value, spec, set } = useParam(id);
  const mapAttrs = useMapAttrs(id);
  const target = modTarget(id);
  const connections = useModConnections();
  const dragging = useModDragging();
  const mods = target ? connections.filter(c => c.target === id).map(c => ({ amount: c.amount, bipolar: c.bipolar, color: modSource(c.source).color })) : undefined;
  const modDrop = target && dragging !== null ? (modSource(dragging).voice && !target.voice ? 'voice-only' : 'ok') : null;
  return <KnobView value={value} spec={spec} onChange={set} mapAttrs={mapAttrs} mods={mods} modDrop={modDrop}
    onModDrop={target ? source => void connectMod(connections, source, id) : undefined} {...rest} />;
}
