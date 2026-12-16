// v36: coarse / fine steps and typed values.
import { describe, expect, it } from 'vitest';
import { formatValue, makeSpec, parseEntry, quantize, stepValue } from './spec';
import { splitReadout } from '../ui/ValueReadout';

describe('steps land on whole readout units', () => {
  it('tune moves cent by cent, not in decimals', () => {
    const tune = makeSpec('synthTune', -100, 100);
    expect(tune.unit).toBe('ct');
    expect(quantize(tune, 12.37)).toBe(12);
    expect(quantize(tune, 12.37, true)).toBe(12.4);
    expect(stepValue(tune, 0, 1)).toBe(1);
    expect(stepValue(tune, 0, -10)).toBe(-10);
    expect(stepValue(tune, 0, 1, true)).toBe(0.1);
    expect(stepValue(tune, -3.5, 1)).toBe(-3);    // from a typed decimal: next whole cent
    expect(stepValue(tune, -3.5, -1)).toBe(-4);
  });
  it('volume moves percent by percent', () => {
    const vol = makeSpec('synthMasterVol', 0, 1.5);
    expect(quantize(vol, 0.8137)).toBe(0.81);
    expect(stepValue(vol, 0.81, 1)).toBe(0.82);
    expect(quantize(vol, 1.5)).toBe(1.5);   // ends stay reachable
  });
  it('dB, ms and Hz grids', () => {
    expect(quantize(makeSpec('outGainDb', -24, 24), -3.46)).toBe(-3);
    expect(quantize(makeSpec('delayTimeMs', 1, 2000), 250.7)).toBe(251);
    const f = makeSpec('L1_cut', 20, 20000);
    expect(quantize(f, 437.6)).toBe(438);
    expect(quantize(f, 4376)).toBe(4380);
    expect(stepValue(f, 999, 1)).toBe(1000);
  });
});

describe('typed values', () => {
  const attack = makeSpec('L1_atk', 0.001, 10);
  it('accepts units and follows the displayed unit for bare numbers', () => {
    expect(parseEntry(attack, '250 ms', 0.5)).toBeCloseTo(0.25);
    expect(parseEntry(attack, '1.5s', 0.5)).toBeCloseTo(1.5);
    expect(parseEntry(attack, '300', 0.12)).toBeCloseTo(0.3);       // shows "120 ms" → 300 ms
    expect(parseEntry(attack, '2', 1.5)).toBeCloseTo(2);            // shows "1.5 s" → 2 s
    const f = makeSpec('L1_cut', 20, 20000);
    expect(parseEntry(f, '2k', 440)).toBe(2000);
    expect(parseEntry(f, '2.5', 4000)).toBe(2500);                  // shows "4 kHz" → 2.5 kHz
    expect(parseEntry(f, '800', 4000)).toBe(800);                   // obvious Hz value
  });
  it('keeps the decimals typed (no grid on typed values)', () => {
    expect(parseEntry(makeSpec('synthTune', -100, 100), '-3.25', 0)).toBe(-3.25);
    expect(parseEntry(makeSpec('outGainDb', -24, 24), '+2,5 dB', 0)).toBe(2.5);   // comma decimal
    expect(parseEntry(makeSpec('L1_oscALevel', 0, 1), '72.5', 1)).toBeCloseTo(0.725);
  });
  it('readouts keep typed decimals visible', () => {
    expect(formatValue(makeSpec('L1_oscALevel', 0, 1), 0.725)).toBe('72.5 %');
    expect(formatValue(makeSpec('L1_oscALevel', 0, 1), 0.72)).toBe('72 %');
    expect(formatValue(makeSpec('delayTimeMs', 1, 2000), 250.5)).toBe('250.5 ms');
    expect(formatValue(makeSpec('delayTimeMs', 1, 2000), 250)).toBe('250 ms');
  });
  it('volumes read 0–100 of their real range; entry inverts it', () => {
    const vol = makeSpec('synthMasterVol', 0, 1.5);
    expect(formatValue(vol, 1.5)).toBe('100');
    expect(formatValue(vol, 0.75)).toBe('50');
    expect(formatValue(vol, 1)).toBe('67');                    // unity gain = 2/3 of the range
    expect(formatValue(vol, 0.8137)).toBe('54');               // whole numbers on screen only
    expect(parseEntry(vol, '50', 1)).toBeCloseTo(0.75);
    expect(parseEntry(vol, '100', 1)).toBe(1.5);
    expect(parseEntry(vol, '67.5', 1)).toBeCloseTo(1.0125);    // typed decimals keep their precision
    expect(parseEntry(vol, '140', 1)).toBe(1.5);               // clamped to the real range
    for (const id of ['volume', 'pianoVolume', 'organVolume', 'pianoLayerVol3', 'L4_vol']) expect(formatValue(makeSpec(id, 0, 1.5), 1.5)).toBe('100');
    // Not volumes: levels of oscillators / sends and every dB control keep their units.
    expect(formatValue(makeSpec('L1_lfoVolume', -1, 1), 0.5)).toBe('50 %');
    expect(formatValue(makeSpec('synthOutGainDb', -24, 24), -3)).toBe('-3 dB');
  });
  it('pan, booleans, clamping and garbage', () => {
    const pan = makeSpec('synthPan', -1, 1);
    expect(parseEntry(pan, 'L30', 0)).toBeCloseTo(-0.3);
    expect(parseEntry(pan, 'C', 0.4)).toBe(0);
    expect(parseEntry(makeSpec('chorusEnabled', 0, 1), 'on', 0)).toBe(1);
    expect(parseEntry(makeSpec('outGainDb', -24, 24), '99', 0)).toBe(24);
    expect(parseEntry(makeSpec('outGainDb', -24, 24), 'abc', 0)).toBeUndefined();
  });
  it('inverts a custom readout (studio slot knobs)', () => {
    const norm = makeSpec('studioSlot0_0_p3', 0, 1);
    const fmt = (v: number) => `${Math.round(20 * 100 ** v)} ms`;      // DELAY v4 TIME
    const v = parseEntry(norm, '500', 0.5, fmt)!;
    expect(Math.abs(20 * 100 ** v - 500)).toBeLessThan(1);
    expect(parseEntry(norm, 'NEGRA', 0.5, () => 'NEGRA')).toBeUndefined();
  });
});

describe('readout split', () => {
  it('separates number and unit', () => {
    expect(splitReadout('+12.5 dB')).toEqual(['+12.5', 'dB']);
    expect(splitReadout('L30')).toEqual(['L30', '']);
    expect(splitReadout('ON')).toEqual(['ON', '']);
    expect(splitReadout('×1.20')).toEqual(['×1.20', '']);
  });
});
