import { describe, expect, it } from 'vitest';
import { KeyHolds } from './keyHolds';

const recorder = () => { const log: string[] = []; return { log, holds: new KeyHolds((n, on) => log.push(`${on ? 'on' : 'off'} ${n}`)) }; };

describe('KeyHolds (v40 virtual keyboard)', () => {
  it('one pointer: on, then off', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.up(1, 60);
    expect(log).toEqual(['on 60', 'off 60']);
  });
  it('two fingers on the same key: off only when both lift', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.down(2, 60); holds.up(1); expect(log).toEqual(['on 60']);
    holds.up(2); expect(log).toEqual(['on 60', 'off 60']);
  });
  it('multitouch chord releases each key on its own', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.down(2, 64); holds.down(3, 67); holds.up(2);
    expect(log).toEqual(['on 60', 'on 64', 'on 67', 'off 64']);
    expect(holds.size).toBe(2);
  });
  it('a pointer moving to another key releases the previous one', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.down(1, 62);
    expect(log).toEqual(['on 60', 'off 60', 'on 62']);
  });
  it('a leave event for another key does not release this pointer', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.up(1, 61);
    expect(log).toEqual(['on 60']);
  });
  it('releaseAll (hidden keyboard, blur, background) leaves nothing held', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.down(2, 64); holds.releaseAll();
    expect(log.filter(l => l.startsWith('off')).sort()).toEqual(['off 60', 'off 64']);
    expect(holds.size).toBe(0);
    holds.releaseAll(); expect(log).toHaveLength(4);   // idempotent
  });
  it('duplicate up events are harmless', () => {
    const { log, holds } = recorder();
    holds.down(1, 60); holds.up(1); holds.up(1); holds.up(1, 60);
    expect(log).toEqual(['on 60', 'off 60']);
  });
});
