// v56: interface style (look of the controls), independent of the colour theme (store/theme.ts).
// Each part can be MODERNO (the current controls) or VINTAGE (80s/90s hardware: textures, screws,
// ribbed knobs, metal fader caps, lamp buttons, 7-segment numbers, LED meters, ivory keys).
// Stored per browser like the theme and applied to <html data-ui-*> before the first render.
// Changed only from SETTINGS › PANTALLA.
import { useSyncExternalStore } from 'react';

export type StyleLook = 'modern' | 'vintage';
export const STYLE_PARTS = [
  { id: 'surfaces', label: 'FONDOS', hint: 'Textura del chasis, metal cepillado en la cabecera, tornillos y títulos de panel' },
  { id: 'knobs', label: 'KNOBS', hint: 'Perilla estriada con escala impresa (VINTAGE) o arco de valor (MODERNO)' },
  { id: 'faders', label: 'FADERS', hint: 'Tapa metálica con escala lateral (no cambia las drawbars del órgano)' },
  { id: 'buttons', label: 'BOTONES · LEDS', hint: 'Teclas que se iluminan al activarse y LEDs tipo lámpara' },
  { id: 'displays', label: 'PANTALLAS', hint: 'Números de 7 segmentos (programa, transpose, octava) y rejilla en las pantallas' },
  { id: 'meters', label: 'MEDIDORES', hint: 'Medidores por segmentos LED' },
  { id: 'keyboard', label: 'TECLADO', hint: 'Teclas marfil y negras biseladas en el teclado en pantalla' },
] as const;
export type StylePart = (typeof STYLE_PARTS)[number]['id'];
export type UiStyle = Record<StylePart, StyleLook>;

const KEY = 'liveStage.uiStyle';
const PARTS = STYLE_PARTS.map(p => p.id) as StylePart[];
export const uniformStyle = (look: StyleLook): UiStyle =>
  Object.fromEntries(PARTS.map(p => [p, look])) as UiStyle;

function read(): UiStyle {
  const style = uniformStyle('modern');
  try {
    const saved = JSON.parse(localStorage.getItem(KEY) ?? '{}') as Partial<Record<string, unknown>>;
    for (const p of PARTS) if (saved[p] === 'vintage') style[p] = 'vintage';
  } catch { /* corrupt or private mode: modern */ }
  return style;
}

let current: UiStyle = read();
const listeners = new Set<() => void>();

/** <html data-ui-knobs="vintage"> … : the CSS (styles/vintage/*.css) keys every part on its attribute. */
export function applyUiStyle(style: UiStyle = current): void {
  current = style;
  if (typeof document !== 'undefined') {
    const root = document.documentElement;
    for (const p of PARTS) root.setAttribute(`data-ui-${p}`, style[p]);
  }
  try { localStorage.setItem(KEY, JSON.stringify(style)); } catch { /* keep in memory */ }
  listeners.forEach(l => l());
}

export function setStylePart(part: StylePart, look: StyleLook): void {
  applyUiStyle({ ...current, [part]: look });
}

/** 'modern' / 'vintage' when every part agrees, otherwise 'custom'. */
export function stylePreset(style: UiStyle): StyleLook | 'custom' {
  const looks = new Set(PARTS.map(p => style[p]));
  return looks.size === 1 ? [...looks][0] : 'custom';
}

export function useUiStyle(): UiStyle {
  return useSyncExternalStore(cb => { listeners.add(cb); return () => { listeners.delete(cb); }; }, () => current);
}
