// Per-browser interface preferences (not part of programs or presets).
import { useSyncExternalStore } from 'react';

export interface UiPrefs {
  /** Header monitor: MIDI input, voices, pedal and LIVE link. */
  statusBar: boolean;
  /** AUTO: la consola se ajusta al tamaño de la ventana/pantalla (lienzo de referencia 1280×800). */
  uiAutoFit: boolean;
  /** Tamaño de la interfaz en % (relativo al ajuste AUTO, o absoluto con AUTO apagado). */
  uiScale: number;
  /** v40 ANIMACIONES: ON (~30 Hz live frames), REDUCIDAS (~10 Hz, no CSS transitions), OFF (meters off, ~4 Hz). */
  motion: Motion;
}
export type Motion = 'on' | 'reduced' | 'off';
export const MOTIONS: readonly { id: Motion; label: string }[] = [{ id: 'on', label: 'ON' }, { id: 'reduced', label: 'REDUCIDAS' }, { id: 'off', label: 'OFF' }];
const safeMotion = (v: unknown): Motion => (v === 'reduced' || v === 'off' ? v : 'on');
const KEY = 'liveStage.uiPrefs';
export const UI_SCALE_OPTIONS = [75, 85, 90, 100, 110, 120, 135, 150] as const;
const DEFAULTS: UiPrefs = { statusBar: true, uiAutoFit: true, uiScale: 100, motion: 'on' };

export function safeUiScale(value: unknown): number {
  const n = typeof value === 'number' ? value : Number.NaN;
  return UI_SCALE_OPTIONS.includes(n as typeof UI_SCALE_OPTIONS[number]) ? n : 100;
}
/** Paso siguiente/anterior de la escala (atajos ⌘/Ctrl + y −). */
export function stepUiScale(current: number, dir: 1 | -1): number {
  const list = UI_SCALE_OPTIONS as readonly number[];
  const i = list.indexOf(safeUiScale(current));
  return list[Math.max(0, Math.min(list.length - 1, i + dir))];
}

const listeners = new Set<() => void>();

function read(): UiPrefs {
  try {
    // `uiZoom` (versiones anteriores) era un zoom CSS absoluto con otro significado: se descarta.
    const saved = JSON.parse(localStorage.getItem(KEY) ?? '{}') as Partial<UiPrefs> & { uiZoom?: unknown };
    return {
      statusBar: typeof saved.statusBar === 'boolean' ? saved.statusBar : DEFAULTS.statusBar,
      uiAutoFit: typeof saved.uiAutoFit === 'boolean' ? saved.uiAutoFit : DEFAULTS.uiAutoFit,
      uiScale: safeUiScale(saved.uiScale),
      motion: safeMotion(saved.motion),
    };
  }
  catch { return { ...DEFAULTS }; }
}
let current: UiPrefs = read();
/** <html data-motion> drives the CSS (transitions and animations off unless ON). */
const applyMotion = () => { if (typeof document !== 'undefined') document.documentElement.dataset.motion = current.motion; };
applyMotion();

export function getUiPrefs(): UiPrefs { return current; }

export function setUiPref<K extends keyof UiPrefs>(key: K, value: UiPrefs[K]): void {
  current = { ...current, [key]: key === 'uiScale' ? safeUiScale(value) : value };
  try { localStorage.setItem(KEY, JSON.stringify(current)); } catch { /* private mode: keep in memory */ }
  applyMotion();
  listeners.forEach(l => l());
}

export function subscribeUiPrefs(cb: () => void): () => void {
  listeners.add(cb);
  return () => { listeners.delete(cb); };
}

export function useUiPrefs(): UiPrefs {
  return useSyncExternalStore(subscribeUiPrefs, () => current);
}
