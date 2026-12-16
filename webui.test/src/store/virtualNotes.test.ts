import { beforeEach, describe, expect, it, vi } from 'vitest';

// REST fallback of the on-screen keyboard (no socket): requests are answered out of order on
// purpose; the engine must still receive note-on before its note-off.
const h = vi.hoisted(() => ({ received: [] as string[], failOffs: false, delays: [40, 0, 25, 0] as number[], i: 0 }));
vi.mock('../api/client', () => ({
  api: {
    note: (key: number, on: boolean) => new Promise((resolve, reject) => {
      const delay = h.delays[h.i++ % h.delays.length];
      setTimeout(() => {
        if (!on && h.failOffs) { reject(new Error('offline')); return; }
        h.received.push(`${on ? 'on' : 'off'} ${key}`); resolve({ ok: true });
      }, delay);
    }),
  },
}));
import { engine } from './engine';

const settle = () => new Promise(r => setTimeout(r, 200));

describe('virtual keyboard notes over REST (v40)', () => {
  beforeEach(() => { h.received = []; h.failOffs = false; h.i = 0; });

  it('keeps the order even when responses come back out of order', async () => {
    engine.note(60, true); engine.note(60, false); engine.note(62, true); engine.note(62, false);
    await settle();
    expect(h.received).toEqual(['on 60', 'off 60', 'on 62', 'off 62']);
    expect(engine.virtualNotesHeld()).toEqual([]);
  });

  it('a note-off lost while offline is re-sent when the link is back', async () => {
    h.failOffs = true;
    engine.note(64, true); engine.note(64, false);
    await settle();
    expect(h.received).toEqual(['on 64']);
    h.failOffs = false;
    (engine as unknown as { flushVirtualNoteOffs(): void }).flushVirtualNoteOffs();
    await settle();
    expect(h.received).toEqual(['on 64', 'off 64']);
  });

  it('no re-send for a key that is held again', async () => {
    h.failOffs = true;
    engine.note(65, true); engine.note(65, false);
    await settle();
    h.failOffs = false;
    engine.note(65, true);   // pressed again before the link came back
    (engine as unknown as { flushVirtualNoteOffs(): void }).flushVirtualNoteOffs();
    await settle();
    expect(h.received).toEqual(['on 65', 'on 65']);
    expect(engine.virtualNotesHeld()).toEqual([65]);
  });
});
