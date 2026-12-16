// 88-key visualizer (A0–C8). Shows notes held by MIDI (red) or by the sustain
// pedal (amber); clicking a key plays it through the engine.
// v40: every pointer (mouse, pen, each finger) is tracked on its own; a key sounds while at least
// one pointer holds it. Everything the keyboard holds is released when it is hidden / unmounted,
// when the window loses focus or goes to the background, and on pointer cancel — never by PANIC.
import { memo, useEffect, useMemo, useRef } from 'react';
import { engine } from '../store/engine';
import { useEngine } from '../store/hooks';
import { KeyHolds } from './keyHolds';

const FIRST = 21, LAST = 108;
const BLACK = new Set([1, 3, 6, 8, 10]);
const isBlack = (n: number) => BLACK.has(n % 12);

const layout = (() => {
  const whites: number[] = [];
  for (let n = FIRST; n <= LAST; n++) if (!isBlack(n)) whites.push(n);
  const index = new Map(whites.map((n, i) => [n, i]));
  const blacks: { note: number; left: number }[] = [];
  for (let n = FIRST; n <= LAST; n++) if (isBlack(n)) blacks.push({ note: n, left: (index.get(n - 1)! + 1) / whites.length });
  return { whites, blacks, count: whites.length };
})();

const keysSignature = (keys: { k: number; s: number }[] | undefined) => (keys ?? []).map(k => `${k.k}:${k.s}`).join(',');

export const Keyboard = memo(function Keyboard() {
  const signature = useEngine(s => keysSignature(s?.activeKeys));
  const held = useMemo(() => {
    const map = new Map<number, number>();
    if (signature) for (const part of signature.split(',')) { const [k, s] = part.split(':').map(Number); map.set(k, s); }
    return map;
  }, [signature]);
  const holds = useRef<KeyHolds>();
  if (!holds.current) holds.current = new KeyHolds((note, on) => engine.note(note, on, 100));
  useEffect(() => {
    const h = holds.current!;
    const releaseAll = () => h.releaseAll();
    const onVisibility = () => { if (document.hidden) h.releaseAll(); };
    // A release outside any key (the pointer left the window, a capture was lost…).
    const onPointerUp = (e: PointerEvent) => h.up(e.pointerId);
    window.addEventListener('blur', releaseAll);
    window.addEventListener('pointerup', onPointerUp);
    window.addEventListener('pointercancel', onPointerUp);
    document.addEventListener('visibilitychange', onVisibility);
    return () => {
      window.removeEventListener('blur', releaseAll);
      window.removeEventListener('pointerup', onPointerUp);
      window.removeEventListener('pointercancel', onPointerUp);
      document.removeEventListener('visibilitychange', onVisibility);
      h.releaseAll();   // keyboard hidden / unmounted
    };
  }, []);
  const cls = (note: number) => { const s = held.get(note); return s === undefined ? '' : s === 1 ? ' is-down' : ' is-sustained'; };
  const handlers = (note: number) => ({
    onPointerDown: (e: React.PointerEvent) => { e.currentTarget.releasePointerCapture?.(e.pointerId); holds.current!.down(e.pointerId, note); },
    onPointerUp: (e: React.PointerEvent) => holds.current!.up(e.pointerId, note),
    onPointerLeave: (e: React.PointerEvent) => holds.current!.up(e.pointerId, note),
    onPointerCancel: (e: React.PointerEvent) => holds.current!.up(e.pointerId, note),
  });
  return (
    <div className="keyboard" aria-label="Teclado de 88 teclas">
      <div className="keyboard__keys">
        {layout.whites.map(n => (
          <div key={n} className={`key key--white${cls(n)}`} {...handlers(n)}>
            {n % 12 === 0 && <span className="key__label">C{n / 12 - 1}</span>}
          </div>
        ))}
        {layout.blacks.map(({ note, left }) => (
          <div key={note} className={`key key--black${cls(note)}`} style={{ left: `calc(${left * 100}% - var(--black-w) / 2)` }} {...handlers(note)} />
        ))}
      </div>
    </div>
  );
});
