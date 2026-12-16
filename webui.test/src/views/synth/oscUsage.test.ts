import { describe, expect, it } from 'vitest';
import { SYNTH_WAVES } from '../../data/constants';
import { SYNTH_WAVE_GROUPS, oscUsage } from './oscUsage';

describe('synth oscillator usage map', () => {
  it('every waveform is in exactly one family', () => {
    const all = SYNTH_WAVE_GROUPS.flatMap(g => g.waves);
    expect(all.length).toBe(SYNTH_WAVES.length);
    expect(new Set(all).size).toBe(SYNTH_WAVES.length);
  });
  it('the mixer only shows on waveforms that read it', () => {
    expect(oscUsage(0, 0).mix.saw).toBe(false);              // SAW ignores SAW/PULSE/SUB/NOISE levels
    expect(oscUsage(0, 8).mix).toEqual({ saw: true, pulse: true, sub: true, noise: true });   // JUNO DCO
    expect(oscUsage(0, 31).mix.pulse).toBe(false);           // TRIPLE VCO: SAW, VCO2, SUB, NOISE
  });
  it('DCO 2 and wavetable controls follow the engine', () => {
    expect(oscUsage(0, 0).osc2Level || oscUsage(0, 0).osc2Tune).toBe(false);
    expect(oscUsage(0, 7).osc2Tune).toBe(true);                // HARD SYNC: slave ratio
    expect(oscUsage(0, 14).osc2Role).toBe('PLEGADO');
    expect(oscUsage(0, 6).wtTable).toBe(true);                 // WT waveform reads the selected table
    expect(oscUsage(2, 0)).toMatchObject({ wtTable: true, wtMorph: true, wtPosition: false });
    expect(oscUsage(2, 0, 64).wtPosition).toBe(true);           // imported Vital table: MORPH = position
    expect(oscUsage(0, 6).wtMorph).toBe(false);                 // WT waveform on a single-frame table
    expect(oscUsage(0, 6, 64)).toMatchObject({ wtMorph: true, wtPosition: true });
  });
  it('DX7 / MT-32 bypass filter and envelopes; removed engines fall back to the base set', () => {
    expect(oscUsage(5, 0)).toMatchObject({ filter: false, ownVoice: true, drive: false });
    expect(oscUsage(6, 0).filter).toBe(false);
    expect(oscUsage(7, 0)).toMatchObject({ filter: true, filterType: true, ownVoice: false });
  });
});
