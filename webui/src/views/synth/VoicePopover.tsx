// v39 compact voice browsers (DX7 / MT-32): the voice list opens as a panel over the
// editor instead of taking the editor's room. It stays open while voices are auditioned
// and closes with Escape, a click outside or its toggle.
import { useEffect, useRef, useState, type ReactNode, type RefObject } from 'react';

export function usePopover<T extends HTMLElement>(): { open: boolean; setOpen: (o: boolean) => void; ref: RefObject<T> } {
  const [open, setOpen] = useState(false);
  const ref = useRef<T>(null);
  useEffect(() => {
    if (!open) return;
    const onDown = (e: MouseEvent) => { if (ref.current && !ref.current.contains(e.target as Node)) setOpen(false); };
    const onKey = (e: KeyboardEvent) => { if (e.key === 'Escape') setOpen(false); };
    document.addEventListener('mousedown', onDown);
    document.addEventListener('keydown', onKey);
    return () => { document.removeEventListener('mousedown', onDown); document.removeEventListener('keydown', onKey); };
  }, [open]);
  return { open, setOpen, ref };
}

/** The list panel under the browser bar. */
export function VoicePopover({ title, onClose, children }: { title: string; onClose: () => void; children: ReactNode }) {
  return (
    <div className="voice-pop" role="dialog" aria-label={title}>
      <div className="voice-pop__head">
        <span>{title}</span>
        <button type="button" className="voice-pop__close" onClick={onClose} aria-label="Cerrar lista">✕</button>
      </div>
      <div className="voice-pop__body">{children}</div>
    </div>
  );
}
