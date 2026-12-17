// v56 seven-segment number (VINTAGE › PANTALLAS). Pure CSS segments, no font.
// Both forms are rendered: the plain text (MODERNO) and the segments (VINTAGE); the CSS shows one
// according to <html data-ui-displays>. The text stays the accessible name.
import { memo } from 'react';

const SEGMENTS: Record<string, string> = {
  '0': 'abcdef', '1': 'bc', '2': 'abged', '3': 'abgcd', '4': 'fgbc', '5': 'afgcd', '6': 'afgedc',
  '7': 'abc', '8': 'abcdefg', '9': 'abcdfg', '-': 'g', ' ': '',
};

export const SevenSeg = memo(function SevenSeg({ text, digits, className = '' }: { text: string; digits?: number; className?: string }) {
  let chars = [...text.toUpperCase()].filter(c => c !== '+' && c in SEGMENTS);   // no '+' segment: positives unsigned
  if (digits && chars.length < digits) chars = [...Array(digits - chars.length).fill(' '), ...chars];
  return (
    <span className={`seg7 ${className}`}>
      <span className="seg7__text">{text}</span>
      <span className="seg7__digits" role="img" aria-label={text}>
        {chars.map((c, i) => (
          <i key={i} className="seg7__digit" data-segments={SEGMENTS[c]}>
            {['a', 'b', 'c', 'd', 'e', 'f', 'g'].map(s => <b key={s} className={`seg7__s seg7__s--${s}${SEGMENTS[c].includes(s) ? ' is-on' : ''}`} />)}
          </i>
        ))}
      </span>
    </span>
  );
});
