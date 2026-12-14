"""v40 factory bank: 128 synth presets designed from scratch for the four v39 engines.

Quality over quantity: every patch is a deliberate design after a classic instrument
(Juno-60/106, Jupiter-8, Prophet-5, OB-Xa, Minimoog, CS-80, PPG Wave, D-50, JP-8000...) or a
modern wavetable idea, and uses what the v38/v39 voice offers: OSC B/C models, FILTER 2,
waveshaper, unison STACK, WAVETABLE spectral morph / phase distortion, per-voice modulation
(velocity, voice LFO, voice random), attack transients and the synth STUDIO RACK (real
chorus / delay / reverb slots with CANAL -> SLOT sends; the legacy bus FX are not used).

MT-32 is not used: it needs the user's ROM files. DX7 voices come from the cartridges bundled
with Dexed (presets/synth/dx7/factory) and are layered with our own engines.

Every patch shares the same four MACROS so they behave alike on stage:
  MACRO 1 BRILLO  - opens the filter of every own-voice layer
  MACRO 2 MOVIM.  - wavetable morph (WAVETABLE) or resonance (SUSTRACTIVA)
  MACRO 3 ATAQUE  - slower attack and longer release
  MACRO 4 CARÁCTER - drive / waveshaper

    python tools/build_v40_presets.py
    LiveStageVintagePresetsCheck presets/synth/factory --report gains.json > levels.txt
    python tools/build_v40_presets.py --levels levels.txt
    python tools/build_factory_engines.py

--levels: the output of the loudness check run on the bank written without --levels; every
preset gets the OUT GAIN (synthOutGainDb) that brings it to the previous bank's median level.
"""
from __future__ import annotations
import copy, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_engine_presets as ep           # noqa: E402  (DX7 cartridge reader)

ROOT = Path(__file__).resolve().parents[1]
FACTORY = ROOT / 'presets/synth/factory'
CATALOG = ROOT / 'webui/src/data/synthFactory.ts'
COUNT = 128

# ------------------------------------------------------------------ engine enums (src/core/StageTypes.h)
SUB, WTE, DX7 = 0, 2, 5                                    # synthesisType
SAW, PULSE, TRI, SINE_W, SUPERSAW, NOISE_W = 0, 1, 2, 3, 4, 5
JUNO, JUPITER, SUPERPULSE, HARM_ORGAN, PWM_ENS, REESE, TRI_ENS = 8, 9, 11, 18, 21, 24, 28
PD_SAW, PD_RESO, TRIPLE_VCO, SYNC_SWEEP, HYPERSAW, CHIP = 29, 30, 31, 32, 33, 35
OFF, CLASSIC, SINE, WT, FM, STRING, NOISE, SUPER = range(8)                      # OSC B / C models
LP12, HP12, BP12, NOTCH, LADDER, OTA, LP24, HP24, BP24, K35LP, K35HP, DIODE, COMBP, COMBN, VOWEL = range(15)
SOFT, HARD, ASYM, SINESH, FOLD, DIGITAL, FUZZ, RECT = range(1, 9)               # shaper
ST_NORMAL, ST_SUB1, ST_SUB2, ST_OCT, ST_2OCT, ST_FIFTH, ST_2FIFTH, ST_MAJ, ST_MIN, ST_HARM, ST_ODD = range(11)
SP_OFF, SP_VOCODE, SP_FORM, SP_HARM, SP_INHARM, SP_SMEAR, SP_RAND, SP_LOW, SP_HIGH, SP_PHASE, SP_SHEPARD, SP_SKEW = range(12)
DS_OFF, DS_SYNC, DS_FORMANT, DS_QUANT, DS_BEND, DS_SQUEEZE, DS_PULSE = range(7)
TR_BREATH, TR_MALLET, TR_PLUCK, TR_CHIFF, TR_CLICK, TR_GLASS, TR_BOW, TR_SPIT = range(8)
CH1, CH2, PH1, PH2, ECHO, IREV = range(6)                                         # insert units
L_SINE, L_TRI, L_SAW, L_SQUARE, L_SH, L_RANDOM, L_RAMPDN = range(7)              # LFO waves
# Mod sources (src/modules/SynthModMatrix.h)
WHEEL, BEND, AFTER, VEL, KEY, AMPENV, FILTENV = range(7)
LFO_A, RANDOM, MACRO1, VOICE_LFO, VOICE_RAND = 7, 11, 12, 16, 17

# Factory wavetables 0-47 and the bundled Surge selection 48-75 (presets/synth/wavetables/surge).
T = {n: i for i, n in enumerate([
    'Sine', 'Triangle', 'Square', 'Saw', 'Organ', 'Bell', 'Warm Pulse', 'Shimmer', 'Glass', 'Vowel A', 'Vowel O',
    'Metal', 'Analog Formant', 'Hollow', 'Octave', 'Bright Strings', 'Soft Reed', 'Lunar', 'Crystal', 'Nasal',
    'Spectrum', 'Fifth', 'Harmonic', 'Motion', 'Vox Bloom', 'PWM Silk', 'Celesta', 'Reese Spectrum', 'Reed Brass',
    'Digital Choir', 'Sparkle', 'Reso Motion', 'Glass Reed', 'Soft Mallet', 'Aero Pad', 'Acid Formant',
    'Pulse 25', 'Pulse 12', 'Choir Ahh', 'Choir Ooh', 'Clav', 'Harpsichord', 'Vibes', 'Breath Flute', 'Digital Bass',
    'E-Piano Tine', 'Nasal Brass', 'Hollow Square'])}
T.update({n: 48 + i for i, n in enumerate([
    'Sine To Sawtooth', 'Sine To Square', 'Tri-Saw', 'Formants', 'Several Formants', 'PWM', 'Saw Sync', 'Sawtooth Reso',
    'Sine PD HQ', 'Sine FM 2x HQ', 'Sweepy', 'Multi Bandpass Sweep', 'Saw CS-80', 'Primes', 'Pulse Synced 50%', 'Phasey 1',
    'Cello', 'Choir Formant', 'Vocal O Formant 1', 'Digi Organ 2', 'Guitar Electric 1', 'Mallets 1', 'Piano 1',
    'Music Box 1', 'Koto 1', 'Pizz 1', 'Vocal Choir 1', 'New Bell'])})

NOTE = {'1/4': 5, '1/4.': 6, '1/8': 7, '1/8.': 8, '1/16': 9, '1/4T': 13, '1/8T': 14}


def ratio(r: float) -> float:
    """FM oscillator RATIO knob (0..1) for a modulator ratio .25..12."""
    return round((r - .25) / 11.75, 4)


# ------------------------------------------------------------------ layer template (every key of the v39 layer JSON)
INSERT = {'enabled': False, 'rateHz': .5, 'depth': .5, 'mix': .3, 'feedback': .15, 'timeMs': 280.0, 'syncEnabled': False,
          'syncDivision': 5, 'type': 1, 'damping': .45, 'preDelayMs': 12.0}
LAYER = {
    'enabled': True, 'synthesisType': SUB, 'waveType': SAW, 'volume': .7, 'pan': 0.0, 'octave': 0, 'semitones': 0,
    'detuneCents': 0.0, 'cutoffHz': 8000.0, 'resonanceQ': .8, 'attackSec': .005, 'decaySec': 1.0, 'sustainLevel': 1.0,
    'releaseSec': .3, 'unisonVoices': 1, 'unisonDetune': 8.0, 'unisonSpread': .5, 'phaseOffset': 0.0, 'keyTrack': 1.0,
    'velToCutoff': .25, 'velToAmp': .7, 'wavetableIdx': 0, 'wavetableMorph': 0.0, 'fmIndex': 2.0, 'fmRatio': 2.0,
    'filterType': OTA, 'filterEnvAmt': 0.0, 'filterKeyTrack': .5, 'filtAttackSec': .005, 'filtDecaySec': .5,
    'filtSustainLvl': .5, 'filtReleaseSec': .3, 'sawLevel': 1.0, 'pulseLevel': 0.0, 'pulseWidth': .5, 'pwmDepth': 0.0,
    'pwmRateHz': .6, 'subLevel': 0.0, 'noiseLevel': 0.0, 'osc2Level': 0.0, 'osc2Detune': 0.0, 'osc2Semitones': 0,
    'osc2Wave': 0, 'highpassHz': 20.0, 'drive': 0.0, 'voiceMode': 0, 'portamentoEnabled': False, 'portamento': 0.0,
    'glideMode': 1, 'slide': 0.0, 'wheelMode': 0, 'wheelCutoffOctaves': 0.0, 'wheelAmpDb': 0.0,
    'wheelVibratoCents': 25.0, 'wheelVibratoRateHz': 5.2, 'wheelWtMorph': 0.0,
    'seqEnabled': False, 'seqBpm': 120.0, 'seqSteps': 16, 'seqGate': .6, 'seqNotes': [0] * 16,
    'seqAccent': [0] * 16, 'seqSlide': [0] * 16, 'seqDivision': 3, 'seqSync': True,
    'keyLow': 0, 'keyHigh': 127, 'keyTranspose': 0, 'outGainDb': 0.0,
    'eqEnabled': False, 'eqHighPass': 20.0, 'eqLowPass': 20000.0, 'eqHighPassSlope': 12, 'eqLowPassSlope': 12,
    'eqFreq': [160.0, 1100.0, 6500.0], 'eqQ': [.8, 1.0, .8], 'eqGain': [0.0, 0.0, 0.0],
    'insertFx': [dict(INSERT) for _ in range(6)],
    'dx7Voice': '', 'mt32Program': 0, 'mt32Timbre': '', 'mt32Name': '', 'samplePath': '',
    'analog': .15, 'fm4Algorithm': 0, 'fm4Feedback': 0.0, 'fm4VelMod': .5,
    'opRatio': [1.0, 1.0, 1.0, 1.0], 'opLevel': [1.0, .5, .5, .3], 'opAttack': [.002] * 4,
    'opDecay': [1.5, .8, .8, .8], 'opSustain': [.6, .3, .3, .3],
    'laMix': .5, 'laRing': 0.0, 'transientType': 0, 'transientLevel': 0.0, 'transientDecay': .08, 'transientTone': .5,
    # v38 voice
    'oscALevel': 1.0,
    'oscBModel': OFF, 'oscBOct': 0, 'oscBSemi': 0, 'oscBFine': 0.0, 'oscBLevel': .7, 'oscBP1': .5, 'oscBP2': .5, 'oscBP3': 0.0,
    'oscBTable': 0, 'oscBSync': 0,
    'oscCModel': OFF, 'oscCOct': 0, 'oscCSemi': 0, 'oscCFine': 0.0, 'oscCLevel': .7, 'oscCP1': .5, 'oscCP2': .5, 'oscCP3': 0.0,
    'oscCTable': 0, 'oscCSync': 0,
    'ringAB': 0.0, 'fmCB': 0.0,
    'filter2On': 0, 'filter2Type': LP12, 'filterRouting': 0, 'cutoff2Hz': 2000.0, 'resonance2Q': .85,
    'filter2EnvAmt': 0.0, 'filter2KeyTrack': .5,
    'shaperType': 0, 'shaperDrive': .3,
    # v39 unison / wavetable read-out
    'uniPower': 0.0, 'uniBlend': 1.0, 'uniStack': ST_NORMAL, 'uniFrameSpread': 0.0,
    'wtSpecType': SP_OFF, 'wtSpecAmt': .5, 'wtDistType': DS_OFF, 'wtDistAmt': .5, 'wtDistPhase': 0.0,
    'ampEnvMode': 0, 'ampAtkShape': 1, 'ampDecShape': 0, 'ampRelShape': 0,
    'filtEnvMode': 0, 'filtAtkShape': 1, 'filtDecShape': 0, 'filtRelShape': 0,
}
LFO = {'enabled': False, 'waveType': L_SINE, 'rateHz': 5.0, 'depth': .5, 'delaySec': 0.0, 'fadeSec': 0.0, 'destPitch': 0,
       'destCutoff': 0, 'destVolume': 0.0, 'destPan': 0.0, 'destPhase': 0.0, 'keySync': False,
       'deform': 0.0, 'unipolar': False, 'startPhase': 0.0, 'randomStart': False}


def L(**kw):
    """One layer. fx={unit: {...}} switches insert units on; lfo={...} is this layer's LFO."""
    out = copy.deepcopy(LAYER)
    inserts = kw.pop('fx', {})
    for key, value in kw.items():
        if key == 'lfo':
            continue
        assert key in out, key
        out[key] = value
    for unit, params in inserts.items():
        out['insertFx'][unit].update({'enabled': True, **params})
    out['_lfo'] = kw.get('lfo')
    return out


def W(table, **kw):
    """WAVETABLE layer (OSC A reads `table`)."""
    return L(synthesisType=WTE, wavetableIdx=T[table] if isinstance(table, str) else table, **kw)


def juno(**kw):
    """Juno-60 / 106 DCO: saw + PWM pulse + square sub (+ noise) in one oscillator, IR3109-like OTA."""
    base = dict(waveType=JUNO, filterType=OTA, analog=.12)
    base.update(kw)
    return L(**base)


def dx7(cart, index, **kw):
    name, hexvoice = ep.dx7_voice(cart, index)
    lay = L(synthesisType=DX7, filterType=LP12, cutoffHz=20000.0, velToCutoff=0.0, analog=0.0, **kw)
    lay['dx7Voice'] = hexvoice
    lay['_dx7'] = f'{cart} · {name}'
    return lay


def lfo(wave=L_SINE, rate=5.0, depth=.5, pitch=0, cutoff=0, vol=0.0, pan=0.0, delay=0.0, fade=0.0, sync=False, **kw):
    out = dict(LFO)
    out.update(enabled=True, waveType=wave, rateHz=rate, depth=depth, destPitch=pitch, destCutoff=cutoff,
               destVolume=vol, destPan=pan, delaySec=delay, fadeSec=fade, keySync=sync, **kw)
    return out


def M(source, layer, target, amount, bipolar=False, curve=0):
    """Mod matrix connection. layer 0-3 = A-D."""
    return {'source': source, 'target': f'L{layer + 1}_{target}', 'amount': amount, 'bipolar': bipolar, 'curve': curve}


# ------------------------------------------------------------------ STUDIO RACK slots (src/dsp/StageSlotFxRack.h)
DEFAULT_P = [.45, .55, .25, .45, .7, .25, 1.0, .5, .25, .48, .30, .15, .5, 1.0, 1.0, .8,
             .6458333, .30, .40, .50, .70, .50, .65, 0.0]


def slot(type_, version, values):
    p = list(DEFAULT_P)
    for k, v in values.items():
        p[k] = round(float(v), 4)
    return {'type': type_, 'version': version, 'enabled': True, 'params': p}


def chorus(rate=.5, depth=.5, mix=.5, voices=3, width=.9, tone=.65, base_ms=12.0, feedback=0.0):
    """Rack CHORUS v2: rate .12-6 Hz, feedback -.4..+.4, base delay 7-28 ms."""
    return slot(1, 2, {0: (rate - .12) / 5.88, 1: depth, 2: (feedback + .4) / .8, 3: mix, 4: width, 5: tone,
                       6: (voices - 1) / 2, 8: (base_ms - 7) / 21})


def phaser(rate=.3, depth=.6, feedback=.4, mix=.5, stages=6):
    return slot(2, 2, {0: (rate - .1) / 5.9, 1: depth, 2: feedback / .8, 3: mix, 4: (stages - 2) / 6, 5: .3, 6: .55, 7: .25})


def delay(note='1/8.', feedback=.35, level=.6, pingpong=True, damping=.45):
    """Rack STEREO DELAY v4 locked to the MASTER tempo (follows the stage BPM)."""
    return slot(5, 4, {0: level, 2: feedback / .88, 4: 1.0 if pingpong else 0.0, 5: damping,
                       6: (2 + .01) / 3, 7: (NOTE[note] + .5) / 16, 8: (120 - 30) / 270})


def reverb(model='HALL', level=.7, size=.6, damping=.45, predelay_ms=20, diffusion=.8, decay=.55, width=.85):
    """Rack REVERB v3 (ROOM / PLATE / HALL)."""
    m = ['ROOM', 'PLATE', 'HALL'].index(model)
    return slot(6, 3, {0: level, 1: damping, 3: predelay_ms / 240, 4: size, 5: (m + .01) / 4, 6: diffusion, 7: decay, 8: width})


def shimmer(level=.45, space=.75, decay=.55):
    """Rack SHIMMER (Atmosphere v5) with the engine's ambient start values (+12 st, quiet +7 st)."""
    return slot(6, 5, {0: level, 1: .35, 2: .0, 3: 30 / 240, 4: space, 5: (3 + .01) / 4, 6: .75, 7: decay,
                       8: .25, 9: .55, 10: .20, 11: .35, 12: (2 + .01) / 5, 13: .75, 14: .25, 15: .8,
                       16: (7 + 24) / 48, 17: .30, 18: .85, 19: .5, 20: .8, 21: .5, 22: .65, 23: 0.0})


def phaser_rack(**kw):
    return phaser(**kw)


def rack(slots_and_sends):
    """[(slot, sends)] -> studioRack JSON; sends = one value for every layer or a list per layer."""
    sends = [[0.0] * 5 for _ in range(5)]
    slots = []
    for i, (s, send) in enumerate(slots_and_sends):
        slots.append(s)
        per_layer = send if isinstance(send, (list, tuple)) else [send] * 4
        for layer, v in enumerate(per_layer):
            sends[layer][i] = round(float(v), 3)
    while len(slots) < 5:
        slots.append({'type': 0, 'version': 1, 'enabled': False, 'params': list(DEFAULT_P)})
    return {'eqEnabled': True, 'eqDb': [0.0] * 5, 'eqFreq': [60.0, 250.0, 1000.0, 4000.0, 12000.0], 'eqQ': [.9, 1.0, 1.0, 1.0, .9],
            'eqHighPass': 20.0, 'eqLowPass': 20000.0, 'eqHighPassSlope': 12, 'eqLowPassSlope': 12,
            'eqInputDb': 0.0, 'eqOutputDb': 0.0, 'eqPosition': 0, 'slots': slots, 'sends': sends}


SILENT_FX = {k: False for k in ('chorusEnabled', 'delayEnabled', 'reverbEnabled', 'driveEnabled', 'autoPanEnabled',
                                 'phaserEnabled', 'tremoloEnabled', 'flangerEnabled')}


def standard_macros(layers):
    """MACRO 1 brillo, 2 movimiento, 3 ataque, 4 carácter on every own-voice layer."""
    out = []
    for i, lay in enumerate(layers):
        if not lay['enabled'] or lay['synthesisType'] == DX7:
            continue
        out.append(M(MACRO1, i, 'cut', .2))
        if lay['synthesisType'] == WTE:
            out.append(M(MACRO1 + 1, i, 'wtMorph', .4 if lay['wavetableMorph'] < .6 else -.4))
        else:
            out.append(M(MACRO1 + 1, i, 'res', .3))
        out.append(M(MACRO1 + 2, i, 'atk', .35))
        out.append(M(MACRO1 + 2, i, 'rel', .2))
        out.append(M(MACRO1 + 3, i, 'shaperDrive' if lay['shaperType'] else 'drive', .4))
    return out


BANK: list[dict] = []


def P(name, cat, insp, layers, fx=(), mods=(), mono=None, vol=.8, macros=(0.0, 0.0, 0.0, 0.0)):
    """mono = (legato: bool, glide seconds). fx = [(rack slot, sends)]."""
    layers = list(layers)
    while len(layers) < 4:
        layers.append(L(enabled=False))
    lfos = []
    dx7_names = []
    for lay in layers:
        lfos.append(lay.pop('_lfo') or dict(LFO))
        if '_dx7' in lay:
            dx7_names.append(lay.pop('_dx7'))
    matrix = list(mods) + standard_macros(layers)
    assert len(matrix) <= 32, (name, len(matrix))
    params = {
        'synthEnabled': True, 'synthMasterVol': vol, 'synthPan': 0.0, 'synthTune': 0.0, 'synthOutGainDb': 0.0,
        'synthMacroCutoff': 1.0, 'synthWheelGlobalCutoff': 0.0, 'synthWheelGlobalAmpDb': 0.0,
        'layers': layers, 'lfos': lfos,
        'synthVoiceMaster': True, 'synthVoiceMode': 0, 'synthPortamentoEnabled': False, 'synthPortamento': 0.0,
        'synthGlideMode': 1, 'synthSlide': 0.0,
        'synthFx': dict(SILENT_FX), 'synthFxSends': [{'modulation': 0.0, 'delay': 0.0, 'reverb': 0.0}] * 4,
        'modMatrix': matrix, 'synthMacros': list(macros),
        'synthSeqGlobalClock': True, 'synthSeqSharePattern': False,
        'studioRack': rack(fx), 'mappings': [],
    }
    if mono:
        params.update(synthVoiceMode=2 if mono[0] else 1, synthPortamentoEnabled=mono[1] > 0, synthPortamento=mono[1])
    if dx7_names:
        insp = f'{insp} (DX7: {", ".join(dx7_names)})'
    BANK.append({'name': name, 'category': cat, 'inspiration': insp, 'params': params})


# Common effects
JUNO_I = {CH1: {'mix': .5, 'rateHz': .5, 'depth': .55}}
JUNO_II = {CH2: {'mix': .5, 'rateHz': .83, 'depth': .7}}
JUNO_I_II = {CH1: {'mix': .4, 'rateHz': .5, 'depth': .55}, CH2: {'mix': .4, 'rateHz': .83, 'depth': .7}}
HALL = lambda s=.3, **kw: (reverb('HALL', **kw), s)
PLATE = lambda s=.25, **kw: (reverb('PLATE', size=.45, decay=.45, **kw), s)
ROOM = lambda s=.2, **kw: (reverb('ROOM', size=.35, decay=.35, **kw), s)
DLY = lambda note='1/8.', s=.25, **kw: (delay(note, **kw), s)

# =================================================================== BASS
B = 'BASS'
P('Juno-60 · Sub Bass', B, 'Juno DCO: square sub under a soft pulse, OTA low-pass with a short envelope', [
    juno(octave=-1, sawLevel=.0, pulseLevel=.7, pulseWidth=.5, subLevel=.9, cutoffHz=380, resonanceQ=1.2,
         filterEnvAmt=.45, filtDecaySec=.22, filtSustainLvl=.15, attackSec=.002, decaySec=.5, sustainLevel=.85,
         releaseSec=.08, velToCutoff=.35)], fx=[ROOM(.08)], mono=(True, 0.0))
P('Minimoog · Moog Bass', B, 'three VCOs (saw, detuned saw, sub) into the 24 dB ladder, fast filter contour, short glide', [
    L(waveType=TRIPLE_VCO, octave=-1, osc2Level=.7, osc2Detune=6, subLevel=.5, filterType=LADDER, cutoffHz=420,
      resonanceQ=2.2, filterEnvAmt=.55, filtAttackSec=.001, filtDecaySec=.32, filtSustainLvl=.25, attackSec=.002,
      decaySec=.6, sustainLevel=.9, releaseSec=.08, velToCutoff=.3, drive=.2, analog=.25)],
    mono=(True, .035))
P('SH-101 · Rubber Bass', B, 'saw + square sub, resonant 24 dB filter snapping shut, velocity on the snap', [
    juno(octave=-1, sawLevel=.8, pulseLevel=0.0, subLevel=.7, filterType=LP24, cutoffHz=300, resonanceQ=4.0,
         filterEnvAmt=.7, filtDecaySec=.18, filtSustainLvl=.0, attackSec=.001, decaySec=.35, sustainLevel=.7,
         releaseSec=.06, velToCutoff=.5)],
    mods=[M(VEL, 0, 'filtEnv', .25)], mono=(True, .02))
P('Taurus · Pedal Bass', B, 'two saws a few cents apart and a sub an octave down, ladder with a slow bloom', [
    L(waveType=SAW, octave=-2, oscBModel=CLASSIC, oscBLevel=.8, oscBFine=7, oscBP1=.0, oscCModel=SINE, oscCOct=-1,
      oscCLevel=.6, oscCP1=0.0, filterType=LADDER, cutoffHz=260, resonanceQ=1.6, filterEnvAmt=.5, filtAttackSec=.02,
      filtDecaySec=.9, filtSustainLvl=.35, attackSec=.005, decaySec=1.5, sustainLevel=.85, releaseSec=.35,
      shaperType=SOFT, shaperDrive=.3, analog=.3)], fx=[ROOM(.1)], mono=(True, .06))
P('Prophet-5 · Poly-Mod Bass', B, 'OSC C phase-modulates the OSC B saw (poly-mod) with the filter envelope, LP24', [
    L(waveType=SAW, octave=-1, oscALevel=.6, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=.0, oscCModel=SINE, oscCOct=1,
      oscCLevel=0.0, oscCP1=0.0, fmCB=.25, filterType=LP24, cutoffHz=500, resonanceQ=2.0, filterEnvAmt=.55,
      filtDecaySec=.28, filtSustainLvl=.2, attackSec=.002, decaySec=.5, sustainLevel=.8, releaseSec=.1, analog=.2)],
    mods=[M(FILTENV, 0, 'fmCB', .4)], mono=(True, 0.0))
P('MS-20 · Growl Bass', B, 'saw through the K35 low-pass at high resonance and a fuzz stage', [
    L(waveType=SAW, octave=-1, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.3, oscBOct=-1,
      filterType=K35LP, cutoffHz=520, resonanceQ=6.5, filterEnvAmt=.55, filtDecaySec=.3, filtSustainLvl=.25,
      shaperType=FUZZ, shaperDrive=.25, attackSec=.002, decaySec=.5, sustainLevel=.85, releaseSec=.1, velToCutoff=.4)],
    mono=(True, .02))
P('OB-Xa · Punch Bass', B, 'saw + pulse into a 12 dB state-variable low-pass, punchy envelope', [
    L(waveType=SAW, octave=-1, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.4, oscBFine=-5,
      filterType=LP12, cutoffHz=650, resonanceQ=2.0, filterEnvAmt=.6, filtDecaySec=.2, filtSustainLvl=.3,
      attackSec=.001, decaySec=.4, sustainLevel=.8, releaseSec=.08, velToCutoff=.4, analog=.2)],
    mono=(True, 0.0))
P('DX7 · Solid Bass', B, 'DX7 ROM bass with a sine sub underneath for weight on big systems', [
    dx7('rom1a', 14, octave=-1, volume=.75),
    L(waveType=SINE_W, octave=-2, filterType=LP12, cutoffHz=600, attackSec=.003, decaySec=.6, sustainLevel=.8,
      releaseSec=.1, volume=.45, velToAmp=.5)], mono=(True, 0.0))
P('Modern · Reese Bass', B, 'twin detuned saws with unison and a per-voice drifting detune, LP24 and soft drive', [
    L(waveType=REESE, octave=-1, unisonVoices=2, unisonDetune=11, unisonSpread=.6, filterType=LP24, cutoffHz=900,
      resonanceQ=1.4, filterEnvAmt=.25, filtDecaySec=.5, shaperType=SOFT, shaperDrive=.45, attackSec=.004,
      decaySec=.8, sustainLevel=.9, releaseSec=.15, analog=.3,
      lfo=lfo(L_SINE, .25, .6))],
    mods=[M(VOICE_LFO, 0, 'det', .08, bipolar=True), M(WHEEL, 0, 'cut', .3)], mono=(True, .03))
P('Wavetable · Growl Bass', B, 'resonant-saw table: the filter envelope sweeps the frame and a BEND phase distortion per voice', [
    W('Sawtooth Reso', octave=-1, wavetableMorph=.1, wtDistType=DS_BEND, wtDistAmt=.62, filterType=LADDER,
      cutoffHz=1100, resonanceQ=1.8, filterEnvAmt=.4, filtDecaySec=.35, filtSustainLvl=.3, shaperType=ASYM,
      shaperDrive=.3, attackSec=.002, decaySec=.6, sustainLevel=.85, releaseSec=.12)],
    mods=[M(FILTENV, 0, 'wtMorph', .55), M(VEL, 0, 'wtDistAmt', .2)], mono=(True, .02))
P('Modern · Fold Sub', B, 'sine folded by velocity (OSC B fold) over a clean sine sub', [
    L(oscALevel=0.0, octave=-1, oscBModel=SINE, oscBLevel=1.0, oscBP1=0.0, oscBP3=.25, oscCModel=SINE, oscCOct=-1,
      oscCLevel=.6, oscCP1=0.0, filterType=LP24, cutoffHz=2400, attackSec=.002, decaySec=.7, sustainLevel=.8,
      releaseSec=.12, velToCutoff=.2)],
    mods=[M(VEL, 0, 'oscBP3', .45), M(AMPENV, 0, 'oscBP3', .15)], mono=(True, 0.0))
P('Jupiter-8 · Sync Bass', B, 'VCO-2 hard-synced to VCO-1, the envelope sweeps the slave pitch', [
    L(waveType=SAW, octave=-1, oscALevel=.4, oscBModel=CLASSIC, oscBLevel=.8, oscBP1=.0, oscBSemi=7, oscBSync=1,
      filterType=LP24, cutoffHz=1400, resonanceQ=1.2, filterEnvAmt=.35, filtDecaySec=.3, filtSustainLvl=.3,
      attackSec=.002, decaySec=.5, sustainLevel=.8, releaseSec=.1, analog=.15)],
    mods=[M(FILTENV, 0, 'oscBP2', .3)], mono=(True, 0.0))
P('PPG Wave · Digital Bass', B, 'digital-bass table stepped through its frames by the envelope, SSM-style LP24', [
    W('Digital Bass', octave=-1, wavetableMorph=.0, filterType=LP24, cutoffHz=1600, resonanceQ=2.5, filterEnvAmt=.4,
      filtDecaySec=.25, filtSustainLvl=.2, attackSec=.002, decaySec=.45, sustainLevel=.7, releaseSec=.1,
      wtDistType=DS_QUANT, wtDistAmt=.15)],
    mods=[M(AMPENV, 0, 'wtMorph', .5)], mono=(True, 0.0))
P('Modern · Wobble Bass', B, 'saw + square stack; LFO on cutoff, the mod wheel speeds the wobble feel via depth', [
    L(waveType=SAW, octave=-1, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=1.0, oscBOct=-1, filterType=LP24, cutoffHz=500,
      resonanceQ=3.0, shaperType=SOFT, shaperDrive=.5, attackSec=.003, decaySec=.6, sustainLevel=.95, releaseSec=.1,
      lfo=lfo(L_SINE, 2.0, .9, cutoff=0, sync=True))],
    mods=[M(LFO_A, 0, 'cut', .3, bipolar=True), M(WHEEL, 0, 'res', .3)], mono=(True, .02))

# =================================================================== LEAD
LD = 'LEAD'
P('Minimoog · Lead', LD, 'three VCOs into the ladder, glide, delayed vibrato on the wheel', [
    L(waveType=TRIPLE_VCO, osc2Level=.8, osc2Detune=7, subLevel=.3, filterType=LADDER, cutoffHz=1800, resonanceQ=2.0,
      filterEnvAmt=.35, filtAttackSec=.01, filtDecaySec=.6, filtSustainLvl=.55, attackSec=.004, decaySec=.6,
      sustainLevel=.9, releaseSec=.2, drive=.25, analog=.25, wheelVibratoCents=35)],
    fx=[DLY('1/8.', .18, feedback=.3), HALL(.15)], mono=(True, .07))
P('Odyssey · Sync Lead', LD, 'sync sweep (the filter envelope pulls the synced slave up), LP24', [
    L(waveType=SYNC_SWEEP, osc2Level=.6, filterType=LP24, cutoffHz=4200, resonanceQ=1.5, filterEnvAmt=.6,
      filtAttackSec=.005, filtDecaySec=.8, filtSustainLvl=.3, attackSec=.003, decaySec=.6, sustainLevel=.9,
      releaseSec=.2, analog=.2)],
    fx=[DLY('1/8.', .2, feedback=.35), HALL(.12)], mono=(True, .04))
P('Prophet-5 · Poly-Mod Lead', LD, 'poly-mod OSC C -> OSC B; the mod wheel adds the metallic FM', [
    L(waveType=SAW, oscALevel=.5, oscBModel=CLASSIC, oscBLevel=.8, oscBP1=0.0, oscBSemi=0, oscCModel=SINE, oscCSemi=7,
      oscCLevel=0.0, oscCP1=0.0, fmCB=.12, filterType=LP24, cutoffHz=2600, resonanceQ=2.0, filterEnvAmt=.4,
      filtDecaySec=.5, filtSustainLvl=.5, attackSec=.003, decaySec=.6, sustainLevel=.9, releaseSec=.25, analog=.2)],
    mods=[M(WHEEL, 0, 'fmCB', .55)], fx=[DLY('1/4', .15, feedback=.3), HALL(.15)], mono=(True, .05))
P('JP-8000 · Supersaw Lead', LD, 'seven-saw SUPER oscillator over an octave unison STACK, open LP24, tempo delay', [
    L(oscALevel=0.0, oscBModel=SUPER, oscBLevel=1.0, oscBP1=.45, oscBP2=.75, unisonVoices=2, uniStack=ST_OCT,
      unisonDetune=6, unisonSpread=.8, filterType=LP24, cutoffHz=6500, resonanceQ=1.2, filterEnvAmt=.2,
      filtDecaySec=.6, attackSec=.004, decaySec=.8, sustainLevel=.9, releaseSec=.35)],
    fx=[DLY('1/8.', .25, feedback=.4), HALL(.25, size=.7)], mono=(True, .03))
P('MS-20 · Screamer', LD, 'saw + pulse through K35 high-pass then low-pass at high resonance, fuzz', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.25, oscBFine=6, filterType=K35LP,
      cutoffHz=2200, resonanceQ=7.5, filter2On=1, filter2Type=K35HP, cutoff2Hz=280, resonance2Q=3.0,
      filterEnvAmt=.35, filtDecaySec=.4, filtSustainLvl=.5, shaperType=FUZZ, shaperDrive=.25, attackSec=.003,
      decaySec=.6, sustainLevel=.9, releaseSec=.2)],
    mods=[M(WHEEL, 0, 'cut', .25), M(AFTER, 0, 'res', .2)], fx=[DLY('1/8', .15, feedback=.3), ROOM(.15)], mono=(True, .03))
P('CS-80 · Expressive Lead', LD, 'saw + pulse, aftertouch opens the filter and adds vibrato like the CS-80', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.45, filterType=LP12, cutoffHz=1500,
      resonanceQ=1.5, highpassHz=120, filterEnvAmt=.35, filtAttackSec=.08, filtDecaySec=.8, filtSustainLvl=.5,
      attackSec=.03, decaySec=.8, sustainLevel=.9, releaseSec=.4, analog=.3,
      lfo=lfo(L_SINE, 5.5, 1.0))],
    mods=[M(AFTER, 0, 'cut', .25), M(AFTER, 0, 'det', .06, bipolar=False), M(LFO_A, 0, 'semi', .02, bipolar=True)],
    fx=[HALL(.3, size=.75)], mono=(True, .05))
P('SH-101 · Square Lead', LD, 'narrowing pulse with sub, portamento square lead, delayed vibrato', [
    juno(sawLevel=0.0, pulseLevel=1.0, pulseWidth=.42, subLevel=.35, filterType=LP24, cutoffHz=2600, resonanceQ=1.4,
         filterEnvAmt=.25, filtDecaySec=.5, attackSec=.003, decaySec=.5, sustainLevel=.9, releaseSec=.2,
         lfo=lfo(L_TRI, 5.2, .8, pitch=12, delay=.45, fade=.6))],
    fx=[DLY('1/4.', .2, feedback=.35), HALL(.15)], mono=(True, .09))
P('Wavetable · Vocal Lead', LD, 'O-formant table, FORM SCALE moved by the wheel and VOWEL filter: a talking lead', [
    W('Vocal O Formant 1', wavetableMorph=.35, wtSpecType=SP_FORM, wtSpecAmt=.5, filterType=VOWEL, cutoffHz=850,
      resonanceQ=2.5, attackSec=.01, decaySec=.6, sustainLevel=.9, releaseSec=.25,
      lfo=lfo(L_SINE, 5.0, .7, pitch=10, delay=.3, fade=.5))],
    mods=[M(WHEEL, 0, 'wtSpecAmt', .35), M(AFTER, 0, 'cut', .2)], fx=[DLY('1/8.', .2), HALL(.2)], mono=(True, .05))
P('Modern · Spectral Lead', LD, 'saw table with HARM SCALE swept per voice by the voice LFO, unison 3', [
    W('Tri-Saw', wavetableMorph=.7, wtSpecType=SP_HARM, wtSpecAmt=.5, unisonVoices=3, unisonDetune=9, unisonSpread=.7,
      filterType=LP24, cutoffHz=5200, resonanceQ=1.2, attackSec=.004, decaySec=.6, sustainLevel=.9, releaseSec=.3,
      lfo=lfo(L_TRI, .45, 1.0))],
    mods=[M(VOICE_LFO, 0, 'wtSpecAmt', .15, bipolar=True), M(WHEEL, 0, 'wtSpecAmt', .3)],
    fx=[DLY('1/8.', .22, feedback=.4), HALL(.2)], mono=(True, .03))
P('OB-Xa · Unison Lead', LD, 'four-voice unison saws, resonant 12 dB filter, the classic stacked mono lead', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=0.0, oscBFine=-8, unisonVoices=4, unisonDetune=10,
      unisonSpread=.7, filterType=LP12, cutoffHz=2200, resonanceQ=2.5, filterEnvAmt=.4, filtDecaySec=.6,
      filtSustainLvl=.45, attackSec=.003, decaySec=.6, sustainLevel=.9, releaseSec=.25, analog=.3)],
    fx=[DLY('1/8.', .18), HALL(.18)], mono=(True, .04))
P('Jupiter-8 · Cross-Mod Lead', LD, 'VCO-2 cross-modulates VCO-1 (ring), LP24 and a slow delay', [
    L(waveType=PULSE, pulseWidth=.4, oscBModel=CLASSIC, oscBLevel=.4, oscBP1=0.0, oscBSemi=7, oscBFine=4, ringAB=.35,
      filterType=LP24, cutoffHz=3000, resonanceQ=1.6, filterEnvAmt=.3, filtDecaySec=.6, attackSec=.004,
      decaySec=.6, sustainLevel=.9, releaseSec=.3, analog=.2)],
    mods=[M(WHEEL, 0, 'ringAB', .5)], fx=[DLY('1/4', .22, feedback=.4), HALL(.2)], mono=(True, .05))
P('PPG Wave · Whistle Lead', LD, 'sine-PD table played near pure, morph rises with the note, delayed vibrato', [
    W('Sine PD HQ', wavetableMorph=.08, filterType=LP12, cutoffHz=9000, attackSec=.03, decaySec=.6, sustainLevel=.95,
      releaseSec=.4, transientType=TR_BREATH, transientLevel=.15, transientDecay=.1,
      lfo=lfo(L_SINE, 5.4, .8, pitch=14, delay=.35, fade=.5))],
    mods=[M(KEY, 0, 'wtMorph', .25, bipolar=True), M(AFTER, 0, 'wtMorph', .3)],
    fx=[DLY('1/4.', .2, feedback=.45), HALL(.3, size=.75)], mono=(True, .06))
P('Modern · Chip Lead', LD, '8-bit pulse with a digital envelope, arpeggio-fast vibrato on the wheel', [
    L(waveType=CHIP, filterType=LP12, cutoffHz=12000, ampEnvMode=1, attackSec=.001, decaySec=.3, sustainLevel=.8,
      releaseSec=.08, wheelVibratoCents=60, wheelVibratoRateHz=7.5)],
    fx=[DLY('1/16', .15, feedback=.3), ROOM(.1)], mono=(True, .0))
P('Minimoog · Flute Lead', LD, 'triangle + breath noise through the ladder, soft attack, vibrato', [
    L(waveType=TRI, noiseLevel=.08, filterType=LADDER, cutoffHz=2400, resonanceQ=1.0, attackSec=.05, decaySec=.5,
      sustainLevel=.9, releaseSec=.25, transientType=TR_CHIFF, transientLevel=.25, transientDecay=.06,
      lfo=lfo(L_SINE, 5.0, .7, pitch=12, delay=.4, fade=.6))],
    fx=[HALL(.3, size=.65)], mono=(True, .05))

# =================================================================== PAD
PD = 'PAD'
P('Juno-60 · Warm Pad', PD, 'saw + square sub, high-pass at 150 Hz, OTA low-pass opening slowly, CHORUS II', [
    juno(sawLevel=1.0, pulseLevel=0.0, subLevel=.45, highpassHz=150,
         cutoffHz=2200, resonanceQ=1.0, filterEnvAmt=.2, filtAttackSec=.6, filtDecaySec=2.0, filtSustainLvl=.6,
         attackSec=.6, decaySec=2.0, sustainLevel=.9, releaseSec=1.6, fx=JUNO_II)],
    fx=[HALL(.35, size=.7)])
P('Juno-106 · Chorus Pad', PD, 'PWM pulse only, CHORUS I + II together (the 106 "both buttons" sound)', [
    juno(sawLevel=0.0, pulseLevel=1.0, pulseWidth=.5, pwmDepth=.38, pwmRateHz=.8, subLevel=.25, highpassHz=90,
         cutoffHz=3000, resonanceQ=.9, attackSec=.35, decaySec=1.5, sustainLevel=.9, releaseSec=1.2, fx=JUNO_I_II)],
    fx=[HALL(.3)])
P('Jupiter-8 · Hollow Pad', PD, 'square and an octave saw, LP24 with a slow envelope swell', [
    L(waveType=PULSE, pulseWidth=.5, oscBModel=CLASSIC, oscBOct=1, oscBLevel=.45, oscBP1=0.0, oscBFine=5,
      filterType=LP24, cutoffHz=1400, resonanceQ=1.4, filterEnvAmt=.35, filtAttackSec=1.2, filtDecaySec=2.5,
      filtSustainLvl=.4, attackSec=.9, decaySec=2.0, sustainLevel=.9, releaseSec=2.0, analog=.25)],
    fx=[(chorus(.4, .45, .4), .5), HALL(.4, size=.75)])
P('Prophet-5 · Warm Pad', PD, 'two saws detuned, LP24 opening slowly, gentle drift', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.8, oscBP1=0.0, oscBFine=9, filterType=LP24, cutoffHz=1200,
      resonanceQ=1.2, filterEnvAmt=.3, filtAttackSec=1.0, filtDecaySec=2.0, filtSustainLvl=.6, attackSec=.8,
      decaySec=2.0, sustainLevel=.9, releaseSec=1.8, analog=.35)],
    mods=[M(VOICE_RAND, 0, 'cut', .04, bipolar=True)], fx=[HALL(.4, size=.7)])
P('OB-Xa · Soft Pad', PD, 'unison saws into the 12 dB SEM-style filter, slow attack, wide', [
    L(waveType=SAW, unisonVoices=2, unisonDetune=12, unisonSpread=.9, filterType=LP12, cutoffHz=1800, resonanceQ=1.0,
      filterEnvAmt=.15, filtAttackSec=.8, attackSec=.7, decaySec=2.0, sustainLevel=.9, releaseSec=1.5, analog=.3)],
    fx=[HALL(.4, size=.7)])
P('CS-80 · Blade Pad', PD, 'saw + pulse, high-pass and low-pass together, the filter envelope opens a bright "blade"', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.4, oscBFine=6, filterType=LP12,
      cutoffHz=900, resonanceQ=2.0, highpassHz=220, filterEnvAmt=.55, filtAttackSec=1.4, filtDecaySec=3.0,
      filtSustainLvl=.5, attackSec=.6, decaySec=3.0, sustainLevel=.9, releaseSec=3.0, analog=.3,
      lfo=lfo(L_SINE, 4.8, .5, pitch=6, delay=1.0, fade=1.5))],
    mods=[M(AFTER, 0, 'cut', .2)], fx=[(chorus(.3, .4, .35), .4), HALL(.45, size=.85, decay=.7)])
P('Polysix · Ensemble Pad', PD, 'PWM ensemble oscillator, rack phaser and hall', [
    L(waveType=PWM_ENS, filterType=OTA, cutoffHz=2600, resonanceQ=1.0, attackSec=.5, decaySec=1.5, sustainLevel=.9,
      releaseSec=1.5, analog=.2)],
    fx=[(phaser(.25, .6, .35, .5), .5), HALL(.35)])
P('PPG Wave · Wave Pad', PD, 'Motion table scanned by a slow LFO through an SSM-style LP24', [
    W('Motion', wavetableMorph=.3, filterType=LP24, cutoffHz=3200, resonanceQ=1.6, attackSec=.5, decaySec=2.0,
      sustainLevel=.9, releaseSec=2.0, lfo=lfo(L_TRI, .12, 1.0))],
    mods=[M(LFO_A, 0, 'wtMorph', .3, bipolar=True)], fx=[(chorus(.35, .4, .35), .4), HALL(.4, size=.75)])
P('Wavestation · Vector Pad', PD, 'two tables crossfading by a slow LFO, unison copies spread over the frames', [
    W('Aero Pad', wavetableMorph=.4, unisonVoices=3, unisonDetune=7, uniFrameSpread=.35, filterType=LP12,
      cutoffHz=5000, attackSec=.8, decaySec=2.0, sustainLevel=.9, releaseSec=2.4, oscBModel=WT, oscBTable=T['Glass Reed'],
      oscBLevel=.5, oscBP1=.5, lfo=lfo(L_SINE, .09, 1.0))],
    mods=[M(LFO_A, 0, 'oscALevel', .35, bipolar=True), M(LFO_A, 0, 'oscBLevel', -.35, bipolar=True)],
    fx=[HALL(.45, size=.8)])
P('D-50 · Crystal Pad', PD, 'glass transient + glassy table attack over a soft saw pad (LA-style layering)', [
    W('Glass', wavetableMorph=.25, transientType=TR_GLASS, transientLevel=.35, transientDecay=.25, transientTone=.8,
      ampEnvMode=1, attackSec=.001, decaySec=2.5, sustainLevel=.15, releaseSec=2.0, cutoffHz=12000, volume=.55),
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=0.0, oscBFine=8, filterType=LP24, cutoffHz=1600,
      attackSec=.7, decaySec=2.0, sustainLevel=.9, releaseSec=2.0, volume=.6, fx=JUNO_II)],
    fx=[DLY('1/4.', [.15, .05, 0, 0], feedback=.35), HALL(.45, size=.8)])
P('Modern · Spectral Pad', PD, 'choir table with SMEAR moved per voice and a fifth unison STACK', [
    W('Digital Choir', wavetableMorph=.5, wtSpecType=SP_SMEAR, wtSpecAmt=.35, unisonVoices=3, uniStack=ST_FIFTH,
      unisonDetune=6, uniBlend=.6, filterType=LP24, cutoffHz=4000, attackSec=.9, decaySec=2.0, sustainLevel=.9,
      releaseSec=2.5, lfo=lfo(L_SINE, .2, 1.0))],
    mods=[M(VOICE_LFO, 0, 'wtSpecAmt', .2, bipolar=True), M(VOICE_RAND, 0, 'wtMorph', .15, bipolar=True)],
    fx=[HALL(.45, size=.8)])
P('Modern · Shimmer Pad', PD, 'soft saw pad sent into the SHIMMER (octave-up atmosphere)', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=0.0, oscBFine=7, filterType=LP24, cutoffHz=1800,
      attackSec=.9, decaySec=2.0, sustainLevel=.9, releaseSec=2.5, fx=JUNO_II)],
    fx=[(shimmer(.5), .45)])
P('Modern · Evolving Pad', PD, 'Phasey table with the Sweepy table on OSC B, morph by voice LFO, slow filter', [
    W('Phasey 1', wavetableMorph=.5, oscBModel=WT, oscBTable=T['Sweepy'], oscBLevel=.45, oscBP1=.3, filterType=LP24,
      cutoffHz=2800, resonanceQ=1.5, attackSec=1.2, decaySec=3.0, sustainLevel=.9, releaseSec=3.0,
      lfo=lfo(L_TRI, .15, 1.0))],
    mods=[M(VOICE_LFO, 0, 'wtMorph', .3, bipolar=True), M(VOICE_LFO, 0, 'oscBP1', .3, bipolar=True)],
    fx=[DLY('1/4', .12, feedback=.4), HALL(.45, size=.85)])
P('Jupiter-8 · Sweep Pad', PD, 'saw + pulse, a slow triangle LFO sweeping the LP24', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.35, oscBFine=5, filterType=LP24,
      cutoffHz=1200, resonanceQ=2.5, attackSec=.5, decaySec=2.0, sustainLevel=.9, releaseSec=1.8, analog=.25,
      lfo=lfo(L_TRI, .18, .8))],
    mods=[M(LFO_A, 0, 'cut', .2, bipolar=True)], fx=[(chorus(.3, .4, .35), .4), HALL(.4, size=.75)])
P('Matrix-12 · Dual Filter Pad', PD, 'PWM ensemble through LP12 and BP24 in parallel, filters breathing apart', [
    L(waveType=PWM_ENS, cutoffHz=1500, resonanceQ=2.0, filterType=LP12, filter2On=1, filter2Type=BP24, cutoff2Hz=2600,
      resonance2Q=4.0, filterRouting=1, attackSec=.8, decaySec=2.0, sustainLevel=.9, releaseSec=2.0,
      lfo=lfo(L_SINE, .13, 1.0))],
    mods=[M(LFO_A, 0, 'cutoff2Hz', .2, bipolar=True)], fx=[HALL(.4)])
P('Modern · Dark Drone', PD, 'saw + noise into a key-tracked comb, then a 24 dB low-pass, random motion', [
    L(waveType=SAW, oscBModel=NOISE, oscBLevel=.25, oscBP1=.8, oscBP2=.3, filterType=COMBP, cutoffHz=130,
      resonanceQ=8.0, filterKeyTrack=1.0, filter2On=1, filter2Type=LP24, cutoff2Hz=1400, resonance2Q=1.2,
      attackSec=1.5, decaySec=3.0, sustainLevel=.9, releaseSec=3.5, analog=.35, lfo=lfo(L_RANDOM, .15, .8))],
    mods=[M(LFO_A, 0, 'cutoff2Hz', .15, bipolar=True)], fx=[DLY('1/4.', .15, feedback=.5), HALL(.5, size=.9, decay=.75)])

# =================================================================== STRINGS
S_ = 'STRINGS'
P('Solina · String Ensemble', S_, 'divide-down saws high-passed, triple chorus (both CHORUS units) and a rack phaser', [
    L(waveType=SUPERPULSE, filterType=LP12, cutoffHz=5000, highpassHz=260, attackSec=.25, decaySec=1.0,
      sustainLevel=1.0, releaseSec=.9, velToAmp=.2, fx=JUNO_I_II)],
    fx=[(phaser(.18, .5, .3, .35), .4), HALL(.3)])
P('Juno-60 · Chorus Strings', S_, 'saw DCO, HPF up, OTA open, CHORUS II', [
    juno(sawLevel=1.0, pulseLevel=0.0, subLevel=0.0, highpassHz=200, cutoffHz=4200, attackSec=.3, decaySec=1.2,
         sustainLevel=.95, releaseSec=1.0, velToAmp=.35, fx=JUNO_II)],
    fx=[HALL(.3)])
P('Jupiter-8 · Sweeping Strings', S_, 'two detuned saws, LP24 swept by a slow triangle', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.85, oscBP1=0.0, oscBFine=-7, filterType=LP24, cutoffHz=2400,
      resonanceQ=1.4, attackSec=.4, decaySec=1.5, sustainLevel=.95, releaseSec=1.2, analog=.25,
      lfo=lfo(L_TRI, .22, .7))],
    mods=[M(LFO_A, 0, 'cut', .14, bipolar=True)], fx=[(chorus(.4, .5, .4), .5), HALL(.35)])
P('Prophet-5 · Poly Strings', S_, 'saw + narrow pulse, LP24, vibrato on the wheel', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.5, oscBP1=1.0, oscBP2=.3, oscBFine=4, filterType=LP24,
      cutoffHz=3000, attackSec=.35, decaySec=1.2, sustainLevel=.95, releaseSec=1.0, analog=.25)],
    fx=[(chorus(.5, .35, .3), .35), HALL(.35)])
P('OB-Xa · Strings', S_, 'unison saws into the 12 dB filter, slow swell, wide', [
    L(waveType=SAW, unisonVoices=3, unisonDetune=9, unisonSpread=.85, filterType=LP12, cutoffHz=3600, resonanceQ=.9,
      attackSec=.5, decaySec=1.5, sustainLevel=.95, releaseSec=1.2, analog=.3)],
    fx=[HALL(.35, size=.7)])
P('Omni · Ensemble Strings', S_, 'triangle ensemble + bright saw layer, viola / violin split feel', [
    L(waveType=TRI_ENS, filterType=LP12, cutoffHz=4500, highpassHz=120, attackSec=.3, decaySec=1.0, sustainLevel=1.0,
      releaseSec=1.0, volume=.6, fx=JUNO_I),
    L(waveType=SAW, octave=1, filterType=LP12, cutoffHz=6000, highpassHz=500, attackSec=.45, decaySec=1.0,
      sustainLevel=1.0, releaseSec=1.0, volume=.35, fx=JUNO_II)],
    fx=[(phaser(.15, .45, .3, .3), .35), HALL(.3)])
P('Wavetable · Cello Section', S_, 'cello table with a BOW transient, delayed vibrato and a gentle body EQ', [
    W('Cello', wavetableMorph=.35, unisonVoices=2, unisonDetune=7, filterType=LP12, cutoffHz=4200,
      transientType=TR_BOW, transientLevel=.25, transientDecay=.15, attackSec=.18, decaySec=1.0, sustainLevel=.95,
      releaseSec=.6, lfo=lfo(L_SINE, 5.2, .7, pitch=10, delay=.4, fade=.6))],
    mods=[M(VEL, 0, 'wtMorph', .25)], fx=[HALL(.35, size=.7)])
P('Modern · Bowed Strings', S_, 'string model with a continuous bow exciter, per-voice drift', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.98, oscBP2=.55, oscBP3=.6, cutoffHz=3800,
      attackSec=.3, decaySec=1.0, sustainLevel=1.0, releaseSec=1.0, lfo=lfo(L_SINE, 5.0, .8, pitch=8, delay=.3, fade=.6))],
    mods=[M(VOICE_RAND, 0, 'det', .04, bipolar=True)], fx=[HALL(.4, size=.75)])
P('Wavetable · Pizzicato', S_, 'pizzicato table, short and dry with a small room', [
    W('Pizz 1', wavetableMorph=.3, cutoffHz=5000, filterEnvAmt=.3, filtDecaySec=.2, filtSustainLvl=0.0,
      attackSec=.001, decaySec=.4, sustainLevel=0.0, releaseSec=.3, velToCutoff=.4)],
    mods=[M(VEL, 0, 'wtMorph', .3)], fx=[ROOM(.25), HALL(.15)])
P('CS-80 · Ribbon Strings', S_, 'bright saws where aftertouch swells level and brightness', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=0.0, oscBFine=7, filterType=LP12, cutoffHz=1800,
      highpassHz=160, resonanceQ=1.2, attackSec=.35, decaySec=1.5, sustainLevel=.8, releaseSec=1.2, analog=.3,
      lfo=lfo(L_SINE, 5.0, .5, pitch=6, delay=.6, fade=1.0))],
    mods=[M(AFTER, 0, 'cut', .25), M(AFTER, 0, 'vol', .2)], fx=[(chorus(.35, .4, .35), .4), HALL(.4, size=.8)])

# =================================================================== BRASS
BR = 'BRASS'
P('OB-Xa · Jump Brass', BR, 'two detuned saws, 12 dB filter with a fast brass envelope', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.9, oscBP1=0.0, oscBFine=-9, filterType=LP12, cutoffHz=900,
      resonanceQ=1.3, filterEnvAmt=.6, filtAttackSec=.04, filtDecaySec=.45, filtSustainLvl=.55, attackSec=.012,
      decaySec=.6, sustainLevel=.9, releaseSec=.3, velToCutoff=.35, analog=.3)],
    fx=[ROOM(.15), HALL(.15)])
P('Prophet-5 · Brass', BR, 'saw pair, LP24, brassy filter contour with a little overshoot', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.8, oscBP1=0.0, oscBFine=6, filterType=LP24, cutoffHz=800,
      resonanceQ=1.6, filterEnvAmt=.6, filtAttackSec=.06, filtDecaySec=.5, filtSustainLvl=.5, attackSec=.03,
      decaySec=.7, sustainLevel=.9, releaseSec=.35, velToCutoff=.4, analog=.25)],
    fx=[HALL(.25)])
P('Jupiter-8 · Poly Brass', BR, 'saw + pulse, LP24, chorus ensemble', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.4, oscBFine=5, filterType=LP24,
      cutoffHz=1000, resonanceQ=1.2, filterEnvAmt=.55, filtAttackSec=.08, filtDecaySec=.6, filtSustainLvl=.55,
      attackSec=.04, decaySec=.8, sustainLevel=.9, releaseSec=.4, analog=.25)],
    fx=[(chorus(.5, .4, .3), .4), HALL(.25)])
P('Juno-106 · Synth Brass', BR, 'saw DCO with sub, OTA envelope, CHORUS I', [
    juno(sawLevel=1.0, subLevel=.3, cutoffHz=900, resonanceQ=1.0, filterEnvAmt=.55, filtAttackSec=.05,
         filtDecaySec=.5, filtSustainLvl=.5, attackSec=.02, decaySec=.7, sustainLevel=.9, releaseSec=.3, fx=JUNO_I)],
    fx=[HALL(.25)])
P('CS-80 · Velocity Brass', BR, 'velocity opens the filter and shortens the attack; aftertouch growl', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.45, filterType=LP12, cutoffHz=700,
      resonanceQ=1.6, highpassHz=90, filterEnvAmt=.5, filtAttackSec=.1, filtDecaySec=.8, filtSustainLvl=.5,
      attackSec=.06, decaySec=.8, sustainLevel=.9, releaseSec=.4, velToCutoff=.55, analog=.3)],
    mods=[M(VEL, 0, 'atk', -.25), M(AFTER, 0, 'cut', .2), M(AFTER, 0, 'drive', .3)], fx=[HALL(.3, size=.7)])
P('Memorymoog · Fat Brass', BR, 'three VCOs per voice into the ladder, a big polyphonic brass', [
    L(waveType=TRIPLE_VCO, osc2Level=.8, osc2Detune=8, subLevel=.3, filterType=LADDER, cutoffHz=850, resonanceQ=1.3,
      filterEnvAmt=.55, filtAttackSec=.06, filtDecaySec=.6, filtSustainLvl=.55, attackSec=.03, decaySec=.8,
      sustainLevel=.9, releaseSec=.35, drive=.2, analog=.3)],
    fx=[HALL(.25)])
P('DX7 · Brass Stack', BR, 'DX7 ROM brass bite over an analog saw section', [
    dx7('rom1a', 0, volume=.55),
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=0.0, oscBFine=7, filterType=LP24, cutoffHz=1100,
      filterEnvAmt=.45, filtAttackSec=.08, filtDecaySec=.6, filtSustainLvl=.55, attackSec=.04, decaySec=.8,
      sustainLevel=.9, releaseSec=.35, volume=.5)],
    fx=[HALL(.25)])
P('Modern · Fifth Brass', BR, 'unison STACK in fifths: every key plays a power-chord brass', [
    L(waveType=SAW, unisonVoices=3, uniStack=ST_FIFTH, unisonDetune=5, uniBlend=.7, filterType=LP24, cutoffHz=900,
      resonanceQ=1.4, filterEnvAmt=.55, filtAttackSec=.05, filtDecaySec=.5, filtSustainLvl=.5, attackSec=.02,
      decaySec=.7, sustainLevel=.9, releaseSec=.3, shaperType=SOFT, shaperDrive=.3)],
    fx=[HALL(.25)])
P('Matrix-12 · Brass Swell', BR, 'slow swelling brass, filter and level rise together', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=1.0, oscBP2=.45, oscBFine=6, filterType=LP24,
      cutoffHz=600, resonanceQ=1.2, filterEnvAmt=.6, filtAttackSec=.9, filtDecaySec=1.0, filtSustainLvl=.7,
      attackSec=.7, decaySec=1.0, sustainLevel=.95, releaseSec=.6, analog=.3)],
    fx=[(chorus(.4, .4, .3), .3), HALL(.35)])
P('OB-Xa · Disco Stab', BR, 'short saw stab with a snapping filter, plate reverb', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.9, oscBP1=0.0, oscBFine=-8, filterType=LP12, cutoffHz=1100,
      resonanceQ=1.5, filterEnvAmt=.55, filtAttackSec=.005, filtDecaySec=.18, filtSustainLvl=.2, attackSec=.003,
      decaySec=.3, sustainLevel=.25, releaseSec=.15, velToCutoff=.35, analog=.25)],
    fx=[PLATE(.25)])

# =================================================================== KEYS
K = 'KEYS'
P('DX7 · E.Piano + Pad', K, 'the DX7 ROM electric piano with a soft Juno string pad underneath', [
    dx7('rom1a', 10, volume=.7, fx={CH1: {'mix': .3, 'rateHz': .6, 'depth': .4}}),
    juno(sawLevel=1.0, highpassHz=220, cutoffHz=2800, attackSec=.5, decaySec=1.5, sustainLevel=.9, releaseSec=1.2,
         volume=.3, fx=JUNO_II)],
    fx=[HALL(.25)])
P('DX7 · Tine Piano', K, 'bright DX tine piano, chorus and plate', [
    dx7('rom3b', 4, volume=.75, fx={CH1: {'mix': .35, 'rateHz': .55, 'depth': .45}})],
    fx=[PLATE(.2)])
P('Wavetable · Tine Piano', K, 'piano table with a mallet transient; velocity brightens the frame', [
    W('Piano 1', wavetableMorph=.15, cutoffHz=5200, filterEnvAmt=.35, filtDecaySec=1.2, filtSustainLvl=.2,
      velToCutoff=.55, transientType=TR_MALLET, transientLevel=.3, transientDecay=.04, transientTone=.7,
      attackSec=.002, decaySec=2.6, sustainLevel=.15, releaseSec=.5, fx={CH1: {'mix': .3, 'rateHz': .6, 'depth': .4}})],
    mods=[M(VEL, 0, 'wtMorph', .25)], fx=[PLATE(.2)])
P('Juno-60 · Poly Keys', K, 'square DCO keys with a quick filter decay, CHORUS I', [
    juno(sawLevel=0.0, pulseLevel=1.0, pulseWidth=.5, subLevel=.2, cutoffHz=1200, resonanceQ=1.2, filterEnvAmt=.45,
         filtDecaySec=.6, filtSustainLvl=.25, attackSec=.003, decaySec=1.2, sustainLevel=.5, releaseSec=.35,
         velToCutoff=.4, fx=JUNO_I)],
    fx=[ROOM(.15), HALL(.15)])
P('Prophet-5 · Clav', K, 'narrow pulse through a band-pass, plucky envelope, velocity bite', [
    L(waveType=PULSE, pulseWidth=.18, filterType=BP12, cutoffHz=1600, resonanceQ=2.0, filterEnvAmt=.45,
      filtDecaySec=.2, filtSustainLvl=.2, attackSec=.001, decaySec=.6, sustainLevel=.3, releaseSec=.12,
      velToCutoff=.55, transientType=TR_CLICK, transientLevel=.2, transientDecay=.01)],
    mods=[M(VEL, 0, 'res', .2)], fx=[(phaser(.6, .5, .3, .35), .3), ROOM(.15)])
P('Modern · FM Wurli', K, 'FM oscillator ratio 1 and an asymmetric shaper that barks with velocity', [
    L(oscALevel=0.0, oscBModel=FM, oscBLevel=.9, oscBP1=ratio(1), oscBP2=.3, oscBP3=.12, oscCModel=SINE, oscCOct=1,
      oscCLevel=.18, oscCP1=0.0, cutoffHz=3600, filterEnvAmt=.4, filtDecaySec=.5, filtSustainLvl=.3, velToCutoff=.6,
      shaperType=ASYM, shaperDrive=.25, attackSec=.002, decaySec=1.6, sustainLevel=.35, releaseSec=.35,
      fx={PH1: {'mix': .2, 'rateHz': .5, 'depth': .4}})],
    mods=[M(VEL, 0, 'shaperDrive', .4), M(VEL, 0, 'oscBP2', .2)], fx=[ROOM(.2)])
P('Wavetable · Harpsichord', K, 'harpsichord table with a pluck transient and a bright octave', [
    W('Harpsichord', wavetableMorph=.2, oscBModel=CLASSIC, oscBOct=1, oscBLevel=.15, oscBP1=0.0, cutoffHz=8000,
      transientType=TR_PLUCK, transientLevel=.3, transientDecay=.02, transientTone=.8, ampEnvMode=1, attackSec=.001,
      decaySec=2.0, sustainLevel=0.0, releaseSec=.3)],
    fx=[ROOM(.2)])
P('Polysix · Organ', K, 'harmonic-organ oscillator, key click and a rotary-like chorus', [
    L(waveType=HARM_ORGAN, filterType=LP12, cutoffHz=7000, attackSec=.004, decaySec=1.0, sustainLevel=1.0,
      releaseSec=.08, velToAmp=.0, transientType=TR_CLICK, transientLevel=.25, transientDecay=.006,
      fx={CH2: {'mix': .45, 'rateHz': 5.5, 'depth': .35}})],
    fx=[ROOM(.2)])
P('Modern · Lo-Fi Keys', K, 'e-piano tine table through the DIGITAL shaper, wobbling like worn tape', [
    W('E-Piano Tine', wavetableMorph=.25, shaperType=DIGITAL, shaperDrive=.35, cutoffHz=3800, attackSec=.002,
      decaySec=2.0, sustainLevel=.25, releaseSec=.4, lfo=lfo(L_RANDOM, .7, .5, pitch=8))],
    fx=[(chorus(.25, .7, .4, voices=2), .5), ROOM(.2)])
P('CZ-101 · Phase Keys', K, 'phase-distortion saw: the DCW contour (filter envelope) opens the timbre', [
    L(waveType=PD_SAW, osc2Level=.85, filterType=LP12, cutoffHz=12000, filterEnvAmt=.6, filtAttackSec=.002,
      filtDecaySec=.7, filtSustainLvl=.2, attackSec=.002, decaySec=1.5, sustainLevel=.4, releaseSec=.3)],
    fx=[(chorus(.6, .4, .3), .3), ROOM(.2)])
P('Jupiter-8 · Funk Keys', K, 'pulse keys with a fast envelope filter, auto-wah feel on velocity', [
    L(waveType=PULSE, pulseWidth=.35, oscBModel=CLASSIC, oscBLevel=.4, oscBP1=0.0, filterType=LP24, cutoffHz=700,
      resonanceQ=3.0, filterEnvAmt=.6, filtDecaySec=.25, filtSustainLvl=.2, attackSec=.002, decaySec=.6,
      sustainLevel=.5, releaseSec=.15, velToCutoff=.6)],
    fx=[ROOM(.15)])
P('DX7 · Rhodes Chorus', K, 'classic DX Rhodes voice through a chorus and a plate', [
    dx7('SynprezFM_04', 22, volume=.75, fx={CH2: {'mix': .3, 'rateHz': .7, 'depth': .5}})],
    fx=[PLATE(.2)])

# =================================================================== BELLS
BL = 'BELLS'
P('DX7 · Tubular Bells', BL, 'DX7 ROM tubular bells with a long hall', [dx7('rom1a', 25, volume=.75)], fx=[HALL(.35, size=.8)])
P('Modern · FM Glass Bells', BL, 'inharmonic FM ratio 3.5 and a two-octave sine, digital contour', [
    L(oscALevel=0.0, oscBModel=FM, oscBLevel=.9, oscBP1=ratio(3.5), oscBP2=.4, oscCModel=SINE, oscCOct=2, oscCLevel=.25,
      oscCP1=0.0, cutoffHz=12000, ampEnvMode=1, attackSec=.001, decaySec=4.0, sustainLevel=0.0, releaseSec=2.5)],
    mods=[M(VEL, 0, 'oscBP2', .3)], fx=[DLY('1/4.', .15, feedback=.35), HALL(.35)])
P('Wavetable · Music Box', BL, 'music-box table with a two-octave sine sparkle', [
    W('Music Box 1', wavetableMorph=.1, oscBModel=SINE, oscBOct=2, oscBLevel=.2, oscBP1=0.0, ampEnvMode=1,
      attackSec=.001, decaySec=2.5, sustainLevel=0.0, releaseSec=1.6)],
    fx=[DLY('1/8.', .15, feedback=.35), HALL(.35)])
P('Wavetable · Celesta', BL, 'celesta table, mallet transient, soft decay', [
    W('Celesta', wavetableMorph=.2, transientType=TR_MALLET, transientLevel=.25, transientDecay=.03, transientTone=.8,
      ampEnvMode=1, attackSec=.001, decaySec=2.2, sustainLevel=0.0, releaseSec=1.2)],
    fx=[HALL(.3)])
P('Modern · Comb Tubes', BL, 'sine + FM through a key-tracked comb filter: metallic tubes', [
    L(waveType=SINE_W, oscALevel=.6, oscBModel=FM, oscBLevel=.6, oscBP1=ratio(2.76), oscBP2=.3, filterType=COMBP,
      cutoffHz=523, resonanceQ=10.0, filterKeyTrack=1.0, filter2On=1, filter2Type=LP12, cutoff2Hz=7000,
      ampEnvMode=1, attackSec=.001, decaySec=5.0, sustainLevel=0.0, releaseSec=3.0)],
    fx=[HALL(.4, size=.8)])
P('Modern · Gamelan', BL, 'ring modulation of two sines a detuned fourth apart, FM sparkle', [
    L(waveType=SINE_W, oscBModel=SINE, oscBSemi=5, oscBFine=23, oscBLevel=0.0, oscBP1=0.0, ringAB=.85, oscCModel=FM,
      oscCLevel=.2, oscCP1=ratio(2.4), oscCP2=.3, ampEnvMode=1, attackSec=.001, decaySec=3.2, sustainLevel=0.0,
      releaseSec=2.0)],
    fx=[HALL(.4)])
P('Wavetable · Vibraphone', BL, 'vibes table with a mallet and the motor tremolo (LFO on level)', [
    W('Vibes', wavetableMorph=.2, transientType=TR_MALLET, transientLevel=.25, transientDecay=.03, ampEnvMode=1,
      attackSec=.001, decaySec=3.0, sustainLevel=0.0, releaseSec=1.5, lfo=lfo(L_SINE, 5.5, .35, vol=.35))],
    fx=[HALL(.3)])
P('Modern · Marimba', BL, 'Karplus-Strong bar with a short decay and a mallet', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.3, oscBP2=.35, cutoffHz=4200, transientType=TR_MALLET,
      transientLevel=.4, transientDecay=.03, transientTone=.5, attackSec=.001, decaySec=1.0, sustainLevel=0.0,
      releaseSec=.4)],
    fx=[ROOM(.2), HALL(.15)])
P('Modern · Kalimba', BL, 'plucked tine: string model plus a high sine partial', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.55, oscBP2=.7, oscCModel=SINE, oscCOct=2, oscCLevel=.15,
      oscCP1=0.0, cutoffHz=8000, transientType=TR_MALLET, transientLevel=.3, transientDecay=.02, transientTone=.8,
      attackSec=.001, decaySec=.9, sustainLevel=0.0, releaseSec=.5)],
    fx=[DLY('1/8.', .12, feedback=.3), HALL(.25)])
P('Modern · Spectral Bell', BL, 'bell table stretched by INHARM SCALE; velocity bends the partials', [
    W('New Bell', wavetableMorph=.3, wtSpecType=SP_INHARM, wtSpecAmt=.62, ampEnvMode=1, attackSec=.001, decaySec=3.5,
      sustainLevel=0.0, releaseSec=2.2, cutoffHz=12000)],
    mods=[M(VEL, 0, 'wtSpecAmt', .15), M(AMPENV, 0, 'wtMorph', .3)], fx=[DLY('1/4', .15, feedback=.4), HALL(.4, size=.8)])

# =================================================================== PLUCK
PL = 'PLUCK'
P('Juno-60 · Pluck', PL, 'saw + square sub DCO, filter snapping shut, CHORUS I', [
    juno(sawLevel=1.0, pulseLevel=0.0, subLevel=.35, cutoffHz=700, resonanceQ=1.6, filterEnvAmt=.6, filtDecaySec=.28,
         filtSustainLvl=0.0, attackSec=.001, decaySec=.6, sustainLevel=.0, releaseSec=.3, velToCutoff=.45, fx=JUNO_I)],
    fx=[DLY('1/8.', .2, feedback=.35), HALL(.2)])
P('JP-8000 · Supersaw Pluck', PL, 'trance pluck: SUPER oscillator, LP24 envelope, tempo delay', [
    L(oscALevel=0.0, oscBModel=SUPER, oscBLevel=1.0, oscBP1=.4, oscBP2=.7, filterType=LP24, cutoffHz=700,
      resonanceQ=1.5, filterEnvAmt=.65, filtDecaySec=.3, filtSustainLvl=0.0, attackSec=.001, decaySec=.45,
      sustainLevel=0.0, releaseSec=.3, velToCutoff=.4)],
    fx=[DLY('1/8.', .3, feedback=.45), HALL(.25, size=.7)])
P('Wavetable · Koto', PL, 'koto table and a bright Karplus string', [
    W('Koto 1', wavetableMorph=.4, oscALevel=.5, oscBModel=STRING, oscBLevel=.7, oscBP1=.5, oscBP2=.8, cutoffHz=6000,
      attackSec=.001, decaySec=1.2, sustainLevel=0.0, releaseSec=.5)],
    mods=[M(VEL, 0, 'oscBP2', .15)], fx=[HALL(.25)])
P('Modern · Concert Harp', PL, 'two string models an octave apart, long ring', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.7, oscBP2=.55, oscCModel=STRING, oscCOct=1, oscCLevel=.35,
      oscCP1=.6, oscCP2=.7, cutoffHz=6000, attackSec=.001, decaySec=3.0, sustainLevel=0.0, releaseSec=1.2)],
    fx=[HALL(.35, size=.75)])
P('Prophet-5 · Pluck', PL, 'poly-mod pluck: the filter envelope also drives OSC C -> B', [
    L(waveType=SAW, oscALevel=.4, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=1.0, oscBP2=.4, oscCModel=SINE, oscCOct=1,
      oscCLevel=0.0, oscCP1=0.0, filterType=LP24, cutoffHz=500, resonanceQ=2.0, filterEnvAmt=.6, filtDecaySec=.3,
      filtSustainLvl=0.0, attackSec=.001, decaySec=.6, sustainLevel=0.0, releaseSec=.3)],
    mods=[M(FILTENV, 0, 'fmCB', .35)], fx=[DLY('1/4', .2, feedback=.35), HALL(.2)])
P('Modern · Sync Pluck', PL, 'hard-synced saw whose slave pitch falls with the envelope', [
    L(waveType=SAW, oscALevel=.3, oscBModel=CLASSIC, oscBLevel=.8, oscBP1=0.0, oscBOct=1, oscBSync=1, filterType=LP24,
      cutoffHz=3000, filterEnvAmt=.4, filtDecaySec=.3, filtSustainLvl=0.0, attackSec=.001, decaySec=.5,
      sustainLevel=0.0, releaseSec=.25)],
    mods=[M(FILTENV, 0, 'oscBFine', .4)], fx=[DLY('1/8.', .2, feedback=.35), HALL(.2)])
P('Modern · Nylon Guitar', PL, 'Karplus string with a soft pluck and a warm body filter', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.6, oscBP2=.4, filterType=LP12, cutoffHz=3800,
      transientType=TR_PLUCK, transientLevel=.2, transientDecay=.02, transientTone=.4, attackSec=.001, decaySec=2.0,
      sustainLevel=0.0, releaseSec=.4, velToCutoff=.4)],
    fx=[ROOM(.2), HALL(.15)])
P('Wavetable · Dance Pluck', PL, 'sync-saw table through a resonant ladder with a fast envelope', [
    W('Saw Sync', wavetableMorph=.6, filterType=LADDER, cutoffHz=1400, resonanceQ=4.0, filterEnvAmt=.7,
      filtAttackSec=.001, filtDecaySec=.22, filtSustainLvl=0.0, attackSec=.001, decaySec=.35, sustainLevel=.2,
      releaseSec=.25)],
    mods=[M(FILTENV, 0, 'wtMorph', .3)], fx=[DLY('1/8.', .25, feedback=.4), HALL(.15)])
P('Modern · Comb Pluck', PL, 'saw through a key-tracked comb and a 12 dB low-pass', [
    L(waveType=SAW, filterType=COMBP, cutoffHz=523, resonanceQ=10.0, filterKeyTrack=1.0, filter2On=1, filter2Type=LP12,
      cutoff2Hz=5000, ampEnvMode=1, attackSec=.001, decaySec=.9, sustainLevel=0.0, releaseSec=.8)],
    fx=[DLY('1/8.', .15, feedback=.35), HALL(.3)])
P('Modern · Steel Guitar', PL, 'bright Karplus string with a soft saturation and a long ring', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.75, oscBP2=.75, cutoffHz=7000, shaperType=SOFT,
      shaperDrive=.2, attackSec=.001, decaySec=3.0, sustainLevel=0.0, releaseSec=.6)],
    fx=[(chorus(.4, .35, .3), .3), HALL(.25)])
P('Modern · Spectral Pluck', PL, 'Vital-style pluck: the spectral LOW PASS of the table closes with the envelope', [
    W('Tri-Saw', wavetableMorph=.8, wtSpecType=SP_LOW, wtSpecAmt=.25, unisonVoices=2, unisonDetune=8, cutoffHz=12000,
      ampEnvMode=1, attackSec=.001, decaySec=.6, sustainLevel=0.0, releaseSec=.4)],
    mods=[M(AMPENV, 0, 'wtSpecAmt', .6, curve=1), M(VEL, 0, 'wtSpecAmt', .15)],
    fx=[DLY('1/8.', .25, feedback=.4), HALL(.2)])
P('Modern · Mallet Pluck Pad', PL, 'mallet table pluck over a quiet sustained pad', [
    W('Mallets 1', wavetableMorph=.3, attackSec=.001, decaySec=.6, sustainLevel=0.0, releaseSec=.5, volume=.65),
    L(waveType=TRI, filterType=LP12, cutoffHz=2400, attackSec=.6, decaySec=1.5, sustainLevel=.8, releaseSec=1.5,
      volume=.3, fx=JUNO_II)],
    fx=[DLY('1/4.', .2, feedback=.4), HALL(.35)])

# =================================================================== POLY (saws, stabs, chords)
PO = 'POLY'
P('JP-8000 · Supersaw Chords', PO, 'wide SUPER oscillator with an octave saw, LP24 open', [
    L(oscALevel=0.0, oscBModel=SUPER, oscBLevel=1.0, oscBP1=.5, oscBP2=.75, oscCModel=CLASSIC, oscCOct=1, oscCLevel=.25,
      oscCP1=0.0, filterType=LP24, cutoffHz=5000, resonanceQ=1.2, attackSec=.01, decaySec=1.0, sustainLevel=.9,
      releaseSec=.5)],
    fx=[DLY('1/8.', .15, feedback=.35), HALL(.3, size=.7)])
P('Modern · Hypersaw', PO, 'hypersaw oscillator with unison spread over the stereo field', [
    L(waveType=HYPERSAW, unisonVoices=2, unisonDetune=14, unisonSpread=1.0, filterType=LP24, cutoffHz=6000,
      attackSec=.01, decaySec=1.0, sustainLevel=.9, releaseSec=.5)],
    fx=[HALL(.3, size=.7)])
P('Juno-106 · Poly Saw', PO, 'saw + sub DCO, open filter, CHORUS I + II', [
    juno(sawLevel=1.0, subLevel=.3, cutoffHz=3500, resonanceQ=1.0, filterEnvAmt=.25, filtDecaySec=.6,
         attackSec=.005, decaySec=1.0, sustainLevel=.85, releaseSec=.4, fx=JUNO_I_II)],
    fx=[HALL(.2)])
P('OB-Xa · Poly Stab', PO, 'big detuned saws, short stab envelope, plate', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.9, oscBP1=0.0, oscBFine=12, filterType=LP12, cutoffHz=2200,
      resonanceQ=1.2, filterEnvAmt=.4, filtDecaySec=.25, filtSustainLvl=.3, attackSec=.003, decaySec=.4,
      sustainLevel=.3, releaseSec=.2, analog=.3)],
    fx=[PLATE(.25)])
P('Prophet-5 · Sync Poly', PO, 'synced OSC B swept by the wheel, LP24', [
    L(waveType=SAW, oscALevel=.4, oscBModel=CLASSIC, oscBLevel=.8, oscBP1=0.0, oscBSemi=5, oscBSync=1, filterType=LP24,
      cutoffHz=3200, resonanceQ=1.3, filterEnvAmt=.3, filtDecaySec=.5, attackSec=.005, decaySec=.8, sustainLevel=.85,
      releaseSec=.4, analog=.2)],
    mods=[M(WHEEL, 0, 'oscBFine', .5)], fx=[DLY('1/8.', .15), HALL(.2)])
P('Modern · Minor Chord Stab', PO, 'unison STACK minor chord: one key plays the whole house / rave stab', [
    L(waveType=SAW, unisonVoices=3, uniStack=ST_MIN, unisonDetune=4, uniBlend=.8, filterType=LP24, cutoffHz=1500,
      resonanceQ=1.8, filterEnvAmt=.5, filtDecaySec=.25, filtSustainLvl=.2, attackSec=.002, decaySec=.4,
      sustainLevel=.3, releaseSec=.25)],
    fx=[DLY('1/8.', .2, feedback=.35), PLATE(.25)])
P('Modern · Rave Hoover', PO, 'pulse-width ensemble an octave down with bending glide, the classic hoover', [
    L(waveType=PWM_ENS, octave=-1, unisonVoices=3, unisonDetune=16, unisonSpread=.9, oscBModel=CLASSIC, oscBLevel=.5,
      oscBP1=0.0, oscBOct=1, filterType=LP12, cutoffHz=4500, attackSec=.01, decaySec=.8, sustainLevel=.9,
      releaseSec=.4, lfo=lfo(L_SINE, .4, .5))],
    mods=[M(AMPENV, 0, 'semi', -.08), M(LFO_A, 0, 'oscBFine', .15, bipolar=True)], fx=[HALL(.25)], mono=(False, .08))
P('Polysix · Poly Pulse', PO, 'PWM pulse poly, OTA filter, rack phaser', [
    juno(sawLevel=0.0, pulseLevel=1.0, pulseWidth=.4, pwmDepth=.25, pwmRateHz=.6, cutoffHz=2600, filterEnvAmt=.3,
         filtDecaySec=.5, attackSec=.004, decaySec=.8, sustainLevel=.8, releaseSec=.4)],
    fx=[(phaser(.3, .55, .35, .4), .5), HALL(.2)])
P('Modern · Octave Saws', PO, 'saw unison STACK at the octave, LP24, wide', [
    L(waveType=SAW, unisonVoices=4, uniStack=ST_OCT, unisonDetune=9, unisonSpread=.9, filterType=LP24, cutoffHz=4200,
      attackSec=.008, decaySec=1.0, sustainLevel=.9, releaseSec=.5)],
    fx=[DLY('1/4', .12, feedback=.3), HALL(.25)])
P('Jupiter-8 · Arp Stab', PO, 'short pulse stab built to drive an external arpeggiator', [
    L(waveType=PULSE, pulseWidth=.45, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=0.0, oscBOct=-1, filterType=LP24,
      cutoffHz=1800, resonanceQ=2.0, filterEnvAmt=.45, filtDecaySec=.18, filtSustainLvl=.1, attackSec=.001,
      decaySec=.25, sustainLevel=0.0, releaseSec=.15)],
    fx=[DLY('1/8.', .25, feedback=.4), HALL(.15)])

# =================================================================== SEQ (internal step sequencer)
SQ = 'SEQ'
ACID = dict(seqEnabled=True, seqSteps=16, seqGate=.5, seqSync=True, seqDivision=3)
P('TB-303 · Acid Line', SQ, 'saw into the diode ladder, accent and slide pattern, asymmetric drive', [
    L(waveType=SAW, octave=-1, filterType=DIODE, cutoffHz=480, resonanceQ=9.0, filterEnvAmt=.7, filtAttackSec=.001,
      filtDecaySec=.22, filtSustainLvl=0.0, shaperType=ASYM, shaperDrive=.35, attackSec=.002, decaySec=.4,
      sustainLevel=.7, releaseSec=.06, **ACID,
      seqNotes=[0, 0, 12, 0, 3, 0, 15, 12, 0, 7, 0, 10, 0, 12, 5, 0],
      seqAccent=[1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0], seqSlide=[0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0])],
    mods=[M(WHEEL, 0, 'cut', .3)], fx=[DLY('1/8.', .2, feedback=.35)], mono=(True, .06))
P('Berlin School · Sequence', SQ, 'saw + sub 16-step pattern through a slowly moving LP24', [
    juno(octave=-1, sawLevel=.9, subLevel=.4, filterType=LP24, cutoffHz=700, resonanceQ=2.5, filterEnvAmt=.5,
         filtDecaySec=.18, filtSustainLvl=.1, attackSec=.002, decaySec=.3, sustainLevel=.4, releaseSec=.1,
         **{**ACID, 'seqGate': .45}, seqNotes=[0, 12, 7, 12, 3, 12, 7, 15, 0, 12, 7, 12, 5, 12, 10, 7],
         lfo=lfo(L_TRI, .07, .8))],
    mods=[M(LFO_A, 0, 'cut', .15, bipolar=True)], fx=[DLY('1/8.', .3, feedback=.5), HALL(.25)], mono=(False, 0.0))
P('Juno-60 · Arp Chords', SQ, 'stepping octaves and fifths, PWM pulse and CHORUS II', [
    juno(sawLevel=.0, pulseLevel=1.0, pwmDepth=.25, cutoffHz=1800, filterEnvAmt=.35, filtDecaySec=.2, attackSec=.002,
         decaySec=.3, sustainLevel=.3, releaseSec=.15, fx=JUNO_II, **{**ACID, 'seqGate': .55, 'seqDivision': 3},
         seqNotes=[0, 7, 12, 19, 24, 19, 12, 7, 0, 7, 12, 19, 24, 19, 12, 7])],
    fx=[DLY('1/8.', .25, feedback=.4), HALL(.25)])
P('Pro-One · Seq Bass', SQ, 'saw + pulse sequenced bass, ladder filter with accents', [
    L(waveType=SAW, octave=-1, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, oscBP2=.4, filterType=LADDER,
      cutoffHz=600, resonanceQ=2.5, filterEnvAmt=.55, filtDecaySec=.2, filtSustainLvl=.1, attackSec=.002,
      decaySec=.3, sustainLevel=.5, releaseSec=.08, **ACID,
      seqNotes=[0, 0, 0, 12, 0, 0, 10, 0, 0, 0, 7, 0, 0, 12, 0, 5],
      seqAccent=[1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 1])],
    mono=(True, 0.0))
P('Modern · Trance Gate Pad', SQ, 'supersaw pad chopped by a square LFO on level (tempo gate)', [
    L(oscALevel=0.0, oscBModel=SUPER, oscBLevel=1.0, oscBP1=.45, oscBP2=.7, filterType=LP24, cutoffHz=4000,
      attackSec=.01, decaySec=1.0, sustainLevel=1.0, releaseSec=.3, lfo=lfo(L_SQUARE, 8.0, 1.0, vol=1.0, sync=True))],
    fx=[DLY('1/8.', .2, feedback=.4), HALL(.3)])
P('Eighties · Bass Pulse', SQ, 'eighth-note octave bass in the style of the 80s synth-pop sequencers', [
    juno(octave=-1, sawLevel=.0, pulseLevel=1.0, pulseWidth=.35, subLevel=.5, cutoffHz=800, resonanceQ=1.5,
         filterEnvAmt=.4, filtDecaySec=.15, filtSustainLvl=.2, attackSec=.002, decaySec=.2, sustainLevel=.5,
         releaseSec=.06, **{**ACID, 'seqSteps': 8, 'seqGate': .6, 'seqDivision': 1},
         seqNotes=[0, 12, 0, 12, 0, 12, 0, 12] + [0] * 8)],
    fx=[ROOM(.1)], mono=(True, 0.0))
P('Modern · Polyrhythm Pluck', SQ, '12-step pluck pattern over 16th notes (shifts against the bar)', [
    W('Mallets 1', wavetableMorph=.4, attackSec=.001, decaySec=.3, sustainLevel=0.0, releaseSec=.2,
      **{**ACID, 'seqSteps': 12, 'seqGate': .4}, seqNotes=[0, 7, 12, 3, 10, 15, 0, 7, 19, 3, 12, 5] + [0] * 4)],
    fx=[DLY('1/8.', .3, feedback=.45), HALL(.3)])
P('Modern · S&H Sequence', SQ, 'sample & hold LFO on cutoff over a repeating note, resonant LP24', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.5, oscBP1=1.0, filterType=LP24, cutoffHz=900, resonanceQ=5.0,
      attackSec=.002, decaySec=.2, sustainLevel=.6, releaseSec=.1, **{**ACID, 'seqGate': .4},
      seqNotes=[0] * 16, lfo=lfo(L_SH, 8.0, 1.0, sync=True))],
    mods=[M(LFO_A, 0, 'cut', .3, bipolar=True)], fx=[DLY('1/8.', .3, feedback=.45), HALL(.2)])

# =================================================================== VOX
VX = 'VOX'
P('Wavetable · Choir Aah', VX, 'choir-aah table with FORM SCALE drift per voice and a soft ensemble', [
    W('Choir Ahh', wavetableMorph=.4, wtSpecType=SP_FORM, wtSpecAmt=.5, unisonVoices=3, unisonDetune=7,
      filterType=LP12, cutoffHz=5000, attackSec=.35, decaySec=1.5, sustainLevel=.95, releaseSec=1.4,
      lfo=lfo(L_SINE, .3, 1.0))],
    mods=[M(VOICE_LFO, 0, 'wtSpecAmt', .06, bipolar=True)], fx=[(chorus(.3, .5, .35), .4), HALL(.4)])
P('Wavetable · Choir Ooh', VX, 'choir-ooh table, darker, slow attack', [
    W('Choir Ooh', wavetableMorph=.4, unisonVoices=2, unisonDetune=6, filterType=LP12, cutoffHz=3200, attackSec=.5,
      decaySec=1.5, sustainLevel=.95, releaseSec=1.6)],
    fx=[HALL(.45, size=.75)])
P('Vowel · Tape Choir', VX, 'vocal-choir table through the VOWEL filter, slow ensemble', [
    W('Vocal Choir 1', wavetableMorph=.5, filterType=VOWEL, cutoffHz=900, resonanceQ=2.0, attackSec=.35, decaySec=1.5,
      sustainLevel=.9, releaseSec=1.4, unisonVoices=3, unisonDetune=8, fx={CH2: {'mix': .45, 'rateHz': .35, 'depth': .6}},
      lfo=lfo(L_SINE, .25, .4, cutoff=150))],
    fx=[HALL(.35)])
P('Formant · Space Voices', VX, 'O-formant table, octave sine and a breathing filter', [
    W('Vocal O Formant 1', wavetableMorph=.35, oscBModel=SINE, oscBOct=1, oscBLevel=.2, oscBP1=0.0, cutoffHz=3000,
      resonanceQ=1.4, attackSec=1.0, decaySec=2.0, sustainLevel=.85, releaseSec=3.0, unisonVoices=2, unisonDetune=7,
      lfo=lfo(L_SINE, .15, .8, cutoff=1200))],
    fx=[DLY('1/4.', .15, feedback=.4), HALL(.5, size=.85)])
P('Modern · Vocoder Pad', VX, 'saw table through the spectral VOCODE morph moved by the mod wheel', [
    W('Several Formants', wavetableMorph=.5, wtSpecType=SP_VOCODE, wtSpecAmt=.5, unisonVoices=2, unisonDetune=6,
      filterType=LP12, cutoffHz=6000, attackSec=.15, decaySec=1.0, sustainLevel=.95, releaseSec=.8)],
    mods=[M(WHEEL, 0, 'wtSpecAmt', .3), M(KEY, 0, 'wtMorph', .2, bipolar=True)], fx=[(chorus(.3, .4, .3), .3), HALL(.3)])
P('Modern · Whisper Voices', VX, 'S&H noise through a resonant vowel filter, airy', [
    L(oscALevel=0.0, oscBModel=NOISE, oscBLevel=1.0, oscBP1=.2, oscBP2=.6, filterType=VOWEL, cutoffHz=700,
      resonanceQ=4.0, attackSec=.6, decaySec=1.5, sustainLevel=.9, releaseSec=1.8, lfo=lfo(L_SINE, .2, 1.0))],
    mods=[M(LFO_A, 0, 'cut', .1, bipolar=True)], fx=[HALL(.45, size=.8)])

# =================================================================== FX
FX_ = 'FX'
P('FX · Rising Sweep', FX_, 'noise + saw, filter and pitch rising over four seconds', [
    L(waveType=SAW, oscBModel=NOISE, oscBLevel=.6, oscBP1=.3, filterType=BP24, cutoffHz=300, resonanceQ=5.0,
      filterEnvAmt=.9, filtAttackSec=4.0, filtDecaySec=1.0, filtSustainLvl=1.0, attackSec=1.0, decaySec=2.0,
      sustainLevel=1.0, releaseSec=2.0)],
    mods=[M(FILTENV, 0, 'semi', .5)], fx=[DLY('1/4', .25, feedback=.5), HALL(.4)])
P('FX · Wind', FX_, 'noise through a resonant BP24 moved by smooth random', [
    L(oscALevel=0.0, oscBModel=NOISE, oscBLevel=1.0, oscBP1=.2, oscBP2=.9, filterType=BP24, cutoffHz=1200, resonanceQ=8.0,
      attackSec=1.5, decaySec=2.0, sustainLevel=1.0, releaseSec=3.0, lfo=lfo(L_RANDOM, .25, 1.0))],
    mods=[M(LFO_A, 0, 'cut', .25, bipolar=True)], fx=[HALL(.5, size=.9)])
P('FX · Laser Zap', FX_, 'sine with a fast pitch drop and PHASE DISP spectral sweep', [
    W('Sine FM 2x HQ', wavetableMorph=.6, wtSpecType=SP_PHASE, wtSpecAmt=.8, ampEnvMode=1, attackSec=.001,
      decaySec=.35, sustainLevel=0.0, releaseSec=.2)],
    mods=[M(AMPENV, 0, 'semi', .9), M(AMPENV, 0, 'wtSpecAmt', -.3)], fx=[DLY('1/8.', .3, feedback=.5), HALL(.2)])
P('FX · Sci-Fi Drone', FX_, 'ring-modulated detuned saws through a comb, random movement', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.0, oscBP1=0.0, oscBSemi=6, oscBFine=13, ringAB=.6,
      filterType=COMBN, cutoffHz=220, resonanceQ=7.0, filter2On=1, filter2Type=LP24, cutoff2Hz=2200,
      attackSec=1.5, decaySec=3.0, sustainLevel=.9, releaseSec=3.0, lfo=lfo(L_RANDOM, .2, 1.0))],
    mods=[M(LFO_A, 0, 'ringAB', .3, bipolar=True), M(LFO_A, 0, 'cutoff2Hz', .15, bipolar=True)],
    fx=[DLY('1/4.', .2, feedback=.55), HALL(.5, size=.9, decay=.8)])
P('FX · Sample & Hold', FX_, 'classic S&H burble: random steps on a resonant filter', [
    L(waveType=SAW, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=1.0, filterType=LP24, cutoffHz=1200, resonanceQ=7.0,
      attackSec=.01, decaySec=1.0, sustainLevel=1.0, releaseSec=.6, lfo=lfo(L_SH, 7.0, 1.0))],
    mods=[M(LFO_A, 0, 'cut', .35, bipolar=True)], fx=[DLY('1/8.', .25, feedback=.45), HALL(.3)])
P('FX · Impact Hit', FX_, 'sub drop + noise burst with a long hall: a cinematic impact', [
    L(waveType=SINE_W, octave=-2, filterType=LP12, cutoffHz=2000, ampEnvMode=1, attackSec=.001, decaySec=1.8,
      sustainLevel=0.0, releaseSec=1.0, volume=.8),
    L(oscALevel=0.0, oscBModel=NOISE, oscBLevel=1.0, oscBP1=.5, oscBP2=.5, filterType=LP24, cutoffHz=6000,
      filterEnvAmt=-.6, filtDecaySec=.8, ampEnvMode=1, attackSec=.001, decaySec=.8, sustainLevel=0.0, releaseSec=.6,
      volume=.5)],
    mods=[M(AMPENV, 0, 'semi', .35)], fx=[HALL([.3, .5, 0, 0], size=.95, decay=.85)])

assert len(BANK) == COUNT, len(BANK)
assert len({p['name'] for p in BANK}) == COUNT, 'duplicate names'


def main():
    # --levels: the text output of LiveStageVintagePresetsCheck (one "<id> <name> <dB> dB" line per
    # preset, measured on the bank written WITHOUT levels). Each preset gets the OUT GAIN that brings
    # it to TARGET_DB, the median of the previous factory bank, so the new bank sits at the same
    # level as the sounds users already have in their programs.
    TARGET_DB = -28.0
    levels = {}
    if '--levels' in sys.argv:
        text = Path(sys.argv[sys.argv.index('--levels') + 1]).read_text(encoding='utf8', errors='replace')
        for m in re.finditer(r'^(?:ok  |FAIL)\s+(\d+)\s.*?(-?\d+\.\d) dB \(', text, re.M):
            levels[int(m.group(1))] = float(m.group(2))
        assert len(levels) == COUNT, len(levels)
    for old in FACTORY.glob('*.json'):
        old.unlink()
    catalog = []
    for pid, entry in enumerate(BANK, start=1):
        params = copy.deepcopy(entry['params'])
        params['synthPresetId'] = pid
        if pid in levels:
            params['synthOutGainDb'] = round(max(-18.0, min(18.0, TARGET_DB - levels[pid])), 1)
        doc = {'factoryId': pid, 'name': entry['name'], 'category': entry['category'],
               'inspiration': entry['inspiration'], 'originalDesign': True, 'params': params}
        (FACTORY / f'{pid:03d}.json').write_text(json.dumps(doc, indent=1, ensure_ascii=False), encoding='utf8')
        catalog.append({'id': pid, 'name': entry['name'], 'category': entry['category']})
    cats = []
    for p in catalog:
        if p['category'] not in cats:
            cats.append(p['category'])
    text = ('// v40 factory bank: 128 presets designed from scratch for the four v39 engines '
            '(tools/build_v40_presets.py, do not edit).\r\n'
            'export interface FactoryPatch { id: number; name: string; category: string }\r\n'
            f'export const SYNTH_FACTORY: readonly FactoryPatch[] = {json.dumps(catalog, ensure_ascii=False, separators=(",", ":"))};\r\n'
            f'export const SYNTH_FACTORY_CATEGORIES: readonly string[] = {json.dumps(cats, ensure_ascii=False)};\r\n')
    CATALOG.write_bytes(text.encode('utf8'))
    print(f'wrote {len(BANK)} presets in {len(cats)} categories')


if __name__ == '__main__':
    main()
