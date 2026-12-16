// v40 PANIC: an emergency path, independent of the ordinary action queue (runAction), so a
// sound load, a save or a modal dialog in progress never delays it.
//   sent      → the command left the UI (socket first, REST as fallback)
//   accepted  → the app acknowledged it (socket ack or HTTP 200)
//   processed → the audio thread ran the all-notes-off pass (live telemetry `panic.processed`)
// The engine keeps its click-free fades: PANIC never cuts voices abruptly.
import { useSyncExternalStore } from 'react';
import { api } from '../api/client';
import { engine } from './engine';
import { notify } from './notify';

export type PanicPhase = 'idle' | 'sent' | 'accepted' | 'processed' | 'unconfirmed' | 'failed';

let phase: PanicPhase = 'idle';
let resetTimer: ReturnType<typeof setTimeout> | undefined;
const listeners = new Set<() => void>();
function setPhase(next: PanicPhase, holdMs = 0) {
  phase = next;
  clearTimeout(resetTimer);
  if (holdMs) resetTimer = setTimeout(() => setPhase('idle'), holdMs);
  listeners.forEach(l => l());
}
export const usePanicPhase = () => useSyncExternalStore(cb => { listeners.add(cb); return () => { listeners.delete(cb); }; }, () => phase);

const processedCount = () => engine.state?.panic?.processed;

/** Waits until the audio thread reports a new all-notes-off pass (or the timeout). */
function waitProcessed(baseline: number, timeoutMs: number): Promise<boolean> {
  return new Promise(resolve => {
    const done = (ok: boolean) => { clearTimeout(timer); unsubscribe(); resolve(ok); };
    const unsubscribe = engine.subscribe(() => { const n = processedCount(); if (n !== undefined && n > baseline) done(true); });
    const timer = setTimeout(() => done(false), timeoutMs);
  });
}

/** Sends PANIC now. Safe to call repeatedly (each call fades whatever is still sounding). */
export async function panic(): Promise<PanicPhase> {
  const baseline = processedCount();
  setPhase('sent');
  let accepted = await engine.panicOverSocket();
  if (!accepted) {
    try { accepted = (await api.panic()).ok; } catch { accepted = false; }
  }
  if (!accepted) {
    setPhase('failed', 4000);
    notify('PANIC: el motor no respondió. Revisa la conexión; si sigue sonando, baja el volumen.', 'error');
    return 'failed';
  }
  setPhase('accepted');
  // Older engines (no telemetry): accepted is the best we can say.
  if (baseline === undefined) { setPhase('accepted', 1500); notify('PANIC enviado: notas apagadas', 'ok'); return 'accepted'; }
  const processed = await waitProcessed(baseline, 2000);
  if (processed) { setPhase('processed', 1500); notify('PANIC: notas apagadas', 'ok'); return 'processed'; }
  setPhase('unconfirmed', 4000);
  notify('PANIC aceptado, pero el audio no lo confirmó (¿audio detenido o desconectado?)', 'error');
  return 'unconfirmed';
}
