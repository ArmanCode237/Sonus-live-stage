import { useEffect, useLayoutEffect, useRef, useState, type ReactNode } from 'react';
import { createPortal } from 'react-dom';
import { panic, usePanicPhase } from '../store/panic';

/** v40: the console isolates its stacking context, so a dialog's backdrop covers the header.
 *  Every dialog draws its own PANIC exactly over the header one: same place, always clickable. */
function ModalPanic() {
  const ref = useRef<HTMLButtonElement>(null);
  const [rect, setRect] = useState<{ left: number; top: number; width: number; height: number } | null>(null);
  const phase = usePanicPhase();
  useLayoutEffect(() => {
    const update = () => {
      const head = document.querySelector('.console .head-panic')?.getBoundingClientRect();
      const box = ref.current?.offsetParent as HTMLElement | null;   // the backdrop (.modal)
      if (!head || head.width === 0 || !box) { setRect(null); return; }
      // Relative to the backdrop, in its own CSS pixels: right under any zoom (native or CSS).
      const b = box.getBoundingClientRect();
      const scale = b.width / (box.offsetWidth || 1) || 1;
      const next = { left: (head.left - b.left) / scale, top: (head.top - b.top) / scale, width: head.width / scale, height: head.height / scale };
      setRect(prev => (prev && Math.abs(prev.left - next.left) < .5 && Math.abs(prev.top - next.top) < .5 && Math.abs(prev.width - next.width) < .5 ? prev : next));
    };
    update();
    // The header reflows after the dialog opens (alerts appear, PANIC's padding follows the
    // space): follow it with a ResizeObserver plus a cheap check every 500 ms.
    const head = document.querySelector('.console__head');
    const observer = head && typeof ResizeObserver !== 'undefined' ? new ResizeObserver(update) : null;
    if (head) observer?.observe(head);
    const timer = window.setInterval(update, 500);
    window.addEventListener('resize', update);
    return () => { window.removeEventListener('resize', update); window.clearInterval(timer); observer?.disconnect(); };
  }, []);
  return (
    <button ref={ref} type="button" className={`head-panic modal__panic is-${phase}`} data-phase={phase}
      style={rect ? { position: 'absolute', ...rect } : { position: 'absolute', visibility: 'hidden' }}
      title="PANIC: apaga todas las notas (con fundido), también con un diálogo abierto" onClick={() => void panic()}>PANIC</button>
  );
}

// Open dialogs, innermost last: Escape only closes the top one (a dialog opened from a dialog).
const stack: object[] = [];
/** True while any dialog is open (inline panels leave Escape to it). */
export const anyModalOpen = () => stack.length > 0;

/** Accessible dialog: Escape and backdrop click close it; focus moves inside.
 *  Rendered into <body> so no panel stacking context (isolation, transform…) can cover it. */
export function Modal({ title, onClose, children, wide }: { title: string; onClose: () => void; children: ReactNode; wide?: boolean }) {
  const ref = useRef<HTMLDivElement>(null);
  // Callers pass inline onClose arrows (a new function on every render). The effect must
  // run ONCE per opening: re-running it on each keystroke moved the focus to the window
  // and back, so text inputs lost focus after every letter (STORE program name).
  const closeRef = useRef(onClose);
  // The opener, read during the first render (before autoFocus moves the focus inside).
  const [opener] = useState(() => document.activeElement as HTMLElement | null);
  closeRef.current = onClose;
  useEffect(() => {
    // Keep autoFocus on a field inside the dialog; otherwise focus the window itself.
    if (!ref.current?.contains(document.activeElement)) ref.current?.focus();
    const token = {};
    stack.push(token);
    const onKey = (e: KeyboardEvent) => { if (e.key === 'Escape' && stack[stack.length - 1] === token) closeRef.current(); };
    window.addEventListener('keydown', onKey);
    return () => { window.removeEventListener('keydown', onKey); stack.splice(stack.indexOf(token), 1); opener?.focus?.(); };
  }, [opener]);
  return createPortal(
    <div className="modal" onPointerDown={e => { if (e.target === e.currentTarget) onClose(); }}>
      <div ref={ref} className={`modal__window${wide ? ' modal__window--wide' : ''}`} role="dialog" aria-modal="true" aria-label={title} tabIndex={-1}>
        <header className="modal__head">
          <h2>{title}</h2>
          <button type="button" className="modal__close" aria-label="Cerrar" onClick={onClose}>×</button>
        </header>
        <div className="modal__body">{children}</div>
      </div>
      <ModalPanic />
    </div>,
    document.body,
  );
}
