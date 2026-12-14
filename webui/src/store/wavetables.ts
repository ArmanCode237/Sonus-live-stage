// v37: the synth's wavetable bank as the engine reports it (48 factory tables + imported
// Vital tables). Shared by every layer editor; reloaded after an import.
import { useSyncExternalStore } from 'react';
import { api } from '../api/client';
import type { WavetableInfo } from '../api/types';
import { SYNTH_WAVETABLES } from '../data/constants';

const fallback: WavetableInfo[] = SYNTH_WAVETABLES.map(name => ({ name, custom: false, source: '', frames: 1, size: 1024 }));
let tables: WavetableInfo[] = fallback;
let loaded = false;
const listeners = new Set<() => void>();
const emit = () => listeners.forEach(l => l());

export function setWavetables(next: WavetableInfo[]): void { tables = next; loaded = true; emit(); }
export async function reloadWavetables(): Promise<void> {
  try { setWavetables(await api.synthWavetables()); } catch { /* keep the factory names */ }
}
export function useWavetables(): WavetableInfo[] {
  if (!loaded) { loaded = true; void reloadWavetables(); }
  return useSyncExternalStore(cb => { listeners.add(cb); return () => { listeners.delete(cb); }; }, () => tables);
}
