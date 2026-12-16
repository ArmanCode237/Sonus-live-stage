// Value readout under knobs and faders. Shows the value (number bright, unit dimmed) and,
// on click / Enter / F2, becomes a text field where an exact value can be typed:
//   "-3", "250 ms", "1.5 s", "2k", "440 Hz", "L30", "C", "ON".
// A bare number uses the unit the readout shows. Enter or leaving the field applies,
// Esc cancels. An unreadable entry is marked and the field stays open.
import { memo, useEffect, useMemo, useRef, useState } from 'react';
import { formatValue, fromNorm, parseEntry, type ParamSpec } from '../params/spec';

/** "+12.5 dB" → ["+12.5", "dB"]; "L30" → ["L30", ""]; texts without a number stay whole. */
export function splitReadout(text: string): [string, string] {
  const m = /^([+\-−±×]?\s?\d[\d.,]*|[LR]\d+)\s*(.*)$/.exec(text.trim());
  return m ? [m[1], m[2]] : [text, ''];
}

/** v42 fixed readout width: the widest text this parameter can show (sampled over its range,
 *  linear and along the knob curve), so the box never grows or shrinks while turning.
 *  Digits are tabular (1ch each); unit letters (drawn at .8em) are wider than a digit, so they
 *  count as 1ch. Capped at 11 characters
 *  (long names are cut with an ellipsis instead of widening the control). */
export function readoutWidth(spec: ParamSpec, format?: (value: number) => string): string {
  let num = 1, unit = 0;
  const measure = (v: number) => {
    const [n, u] = splitReadout(format ? format(v) : formatValue(spec, v));
    num = Math.max(num, n.length); unit = Math.max(unit, u.length);
  };
  const steps = 96;
  for (let i = 0; i <= steps; i++) {
    measure(fromNorm(spec, i / steps));
    measure(spec.min + (spec.max - spec.min) * (i / steps));
  }
  num = Math.min(num, 11); unit = Math.min(unit, 4);
  const chars = num + unit;
  return unit ? `calc(${chars}ch + .32em + 16px)` : `calc(${chars}ch + 16px)`;
}

export interface ValueReadoutProps {
  className: string;
  label: string;
  text: string;
  spec: ParamSpec | undefined;
  value: number | undefined;
  format?: (value: number) => string;
  onCommit: (value: number) => void;
  disabled?: boolean;
  /** Controlled editing state, so the owner (knob, fader) can open it from the keyboard. */
  editing: boolean;
  setEditing: (editing: boolean) => void;
}

export const ValueReadout = memo(function ValueReadout({ className, label, text, spec, value, format, onCommit, disabled, editing, setEditing }: ValueReadoutProps) {
  const [bad, setBad] = useState(false);
  const input = useRef<HTMLInputElement>(null);
  // Text shown when the field opened (the engine may update the readout meanwhile) and a
  // guard so Enter / Esc are not applied a second time by the blur that follows.
  const opened = useRef('');
  const done = useRef(false);
  // Only readouts that show a number (or ON / OFF) can be typed into; names (NEGRA, DUAL…) cannot.
  const editable = spec !== undefined && value !== undefined && !disabled && /\d|^(ON|OFF|C)$/.test(text.trim());
  const width = useMemo(() => (spec ? readoutWidth(spec, format) : undefined), [spec, format]);

  useEffect(() => { if (editing) { opened.current = text; done.current = false; setBad(false); } }, [editing]); // eslint-disable-line react-hooks/exhaustive-deps

  const close = () => { done.current = true; setEditing(false); };
  const commit = (): boolean => {
    if (done.current) return true;
    const draft = input.current?.value ?? '';
    if (!editable || draft.trim() === '' || draft.trim() === opened.current.trim()) { close(); return true; }
    const next = parseEntry(spec, draft, value, format);
    if (next === undefined) { setBad(true); return false; }
    onCommit(next);
    close();
    return true;
  };

  if (editing && editable) {
    // Uncontrolled: the field is born with the current text, fully selected, so typing replaces it.
    return (
      <input ref={input} className={`${className} value-entry${bad ? ' is-invalid' : ''}`} defaultValue={text} spellCheck={false}
        style={{ width: `calc(${Math.max(6, text.length + 2)}ch + 14px)` }}
        autoFocus onFocus={e => e.currentTarget.select()}
        aria-label={`${label}: escribe un valor`} aria-invalid={bad || undefined}
        title="Escribe un valor (p. ej. -3, 250 ms, 1.5 s, 2k). Intro aplica, Esc cancela."
        onChange={() => setBad(false)}
        onKeyDown={e => {
          e.stopPropagation();
          if (e.key === 'Enter') { e.preventDefault(); commit(); }
          else if (e.key === 'Escape') { e.preventDefault(); close(); }
        }}
        onBlur={() => { if (!commit()) close(); }}
        onPointerDown={e => e.stopPropagation()} onWheel={e => e.stopPropagation()} />
    );
  }
  const [num, unit] = splitReadout(text);
  return (
    <output className={`${className}${editable ? ' is-editable' : ''}`} style={width ? { width } : undefined}
      title={editable ? `${label}: clic para escribir un valor exacto` : undefined}
      onClick={editable ? () => setEditing(true) : undefined}>
      <span className="value__num">{num}</span>{unit && <span className="value__unit">{unit}</span>}
    </output>
  );
});
