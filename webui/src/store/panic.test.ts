import { beforeEach, describe, expect, it, vi } from 'vitest';

// The emergency path must not touch the ordinary action queue (runAction / transactions).
const h = vi.hoisted(() => ({
  socketOk: true, httpOk: true, processed: 5 as number | undefined, listeners: new Set<() => void>(),
  calls: [] as string[], notes: [] as [string, string][],
}));
vi.mock('./engine', () => ({
  engine: {
    get state() { return h.processed === undefined ? {} : { panic: { requested: 0, processed: h.processed } }; },
    subscribe: (l: () => void) => { h.listeners.add(l); return () => h.listeners.delete(l); },
    panicOverSocket: async () => { h.calls.push('ws'); return h.socketOk; },
  },
}));
vi.mock('../api/client', () => ({ api: { panic: async () => { h.calls.push('http'); if (!h.httpOk) throw new Error('down'); return { ok: true }; } } }));
vi.mock('./notify', () => ({
  notify: (text: string, kind: string) => h.notes.push([kind, text]),
  runAction: () => { throw new Error('PANIC must not use runAction'); },
}));
import { panic } from './panic';

const audioRuns = () => setTimeout(() => { h.processed = (h.processed ?? 0) + 1; h.listeners.forEach(l => l()); }, 10);

describe('PANIC emergency path (v40)', () => {
  beforeEach(() => { h.socketOk = true; h.httpOk = true; h.processed = 5; h.calls = []; h.notes = []; h.listeners.clear(); });

  it('socket first; processed when the audio thread reports a new pass', async () => {
    audioRuns();
    expect(await panic()).toBe('processed');
    expect(h.calls).toEqual(['ws']);
  });
  it('falls back to REST when the socket is down', async () => {
    h.socketOk = false; audioRuns();
    expect(await panic()).toBe('processed');
    expect(h.calls).toEqual(['ws', 'http']);
  });
  it('reports a failure when nothing answers', async () => {
    h.socketOk = false; h.httpOk = false;
    expect(await panic()).toBe('failed');
    expect(h.notes[0][0]).toBe('error');
  });
  it('accepted but not confirmed by the audio thread is reported, not hidden', async () => {
    vi.useFakeTimers();
    const p = panic();
    await vi.advanceTimersByTimeAsync(2100);
    expect(await p).toBe('unconfirmed');
    vi.useRealTimers();
  });
  it('older engines without telemetry: accepted', async () => {
    h.processed = undefined;
    expect(await panic()).toBe('accepted');
  });
});
