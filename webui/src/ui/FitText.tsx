// v55: program and patch names are never cut with "…" when a smaller size still fits.
// The CSS font size is the maximum; the text shrinks (down to `min` × that size) until it
// fits its box: on one line, or within `lines` lines. Only if it still does not fit at the
// minimum size does the CSS ellipsis / line clamp take over as a last resort.
import { useLayoutEffect, useRef } from 'react';

type Props = { text: string; min?: number; lines?: number; className?: string };

export function FitText({ text, min = 0.6, lines = 1, className = '' }: Props) {
  const ref = useRef<HTMLSpanElement>(null);

  useLayoutEffect(() => {
    const el = ref.current;
    if (!el) return;
    let lastW = -1, lastH = -1;
    const overflows = () => el.scrollWidth > el.clientWidth + 0.5 || (lines > 1 && el.scrollHeight > el.clientHeight + 0.5);
    const fit = () => {
      el.style.fontSize = '';
      if (!el.clientWidth || !overflows()) return;
      const base = parseFloat(getComputedStyle(el).fontSize) || 14;
      let lo = base * min, hi = base;
      for (let i = 0; i < 8; i++) {
        const mid = (lo + hi) / 2;
        el.style.fontSize = `${mid}px`;
        if (overflows()) hi = mid; else lo = mid;
      }
      el.style.fontSize = `${lo}px`;
    };
    fit();
    // Watch the available box, not the text itself: shrinking the text must not refire.
    const box = el.parentElement ?? el;
    const ro = new ResizeObserver(([entry]) => {
      const { width, height } = entry.contentRect;
      if (Math.abs(width - lastW) < 0.5 && (lines === 1 || Math.abs(height - lastH) < 0.5)) return;
      lastW = width; lastH = height;
      fit();
    });
    ro.observe(box);
    let alive = true;
    void document.fonts?.ready.then(() => { if (alive) fit(); });
    return () => { alive = false; ro.disconnect(); };
  }, [text, min, lines]);

  return (
    <span ref={ref} className={`fit-text${lines > 1 ? ' fit-text--multi' : ''} ${className}`}
      style={lines > 1 ? { WebkitLineClamp: lines } : undefined} title={text}>{text}</span>
  );
}
