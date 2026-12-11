// Value readout under knobs and faders. Shows the value (number bright, unit dimmed) and,
// on click / Enter / F2, becomes a text field where an exact value can be typed:
//   "-3", "250 ms", "1.5 s", "2k", "440 Hz", "L30", "C", "ON".
// A bare number uses the unit the readout shows. Enter or leaving the field applies,
// Esc cancels. An unreadable entry is marked and the field stays open.
import { memo, useEffect, useRef, useState } from 'react';
import { parseEntry, type ParamSpec } from '../params/spec';

/** "+12.5 dB" → ["+12.5", "dB"]; "L30" → ["L30", ""]; texts without a number stay whole. */
export function splitReadout(text: string): [string, string] {
  const m = /^([+\-−±×]?\s?\d[\d.,]*|[LR]\d+)\s*(.*)$/.exec(text.trim());
  return m ? [m[1], m[2]] : [text, ''];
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
    <output className={`${className}${editable ? ' is-editable' : ''}`}
      title={editable ? `${label}: clic para escribir un valor exacto` : undefined}
      onClick={editable ? () => setEditing(true) : undefined}>
      <span className="value__num">{num}</span>{unit && <span className="value__unit">{unit}</span>}
    </output>
  );
});
