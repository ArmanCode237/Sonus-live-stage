"""v38 factory presets: replace the 48 patches of the removed engines (FM 2-OP, FM4,
LA HYBRID, LA32) with new designs on the four kept engines.

  * SUSTRACTIVA / WAVETABLE designs use the v38 voice (OSC B / OSC C models, FILTRO 2,
    waveshaper, digital envelopes) designed after the study of Surge XT
    (docs/ANALISIS-SURGE.md). Wavetables 48-75 are the Surge selection shipped in
    presets/synth/wavetables/surge (GPL-3, see CREDITS.txt).
  * 105-112 become real DX7 voices (msfa) from the cartridges bundled with Dexed.

The preset ids keep their slot; names and categories change.

    python tools/build_v38_presets.py [--gains gains.json]
    python tools/build_factory_engines.py

--gains is the {"id": multiplier} report of the loudness check
(LiveStageVintagePresetsCheck presets/synth/factory --report gains.json).
"""
from __future__ import annotations
import copy, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_vintage_presets as vp          # noqa: E402  (layer / lfo / patch templates)
import build_engine_presets as ep           # noqa: E402  (DX7 cartridges)

ROOT = Path(__file__).resolve().parents[1]
FACTORY = ROOT / 'presets/synth/factory'
CATALOG = ROOT / 'webui/src/data/synthFactory.ts'

V38 = {
    'oscALevel': 1.0,
    'oscBModel': 0, 'oscBOct': 0, 'oscBSemi': 0, 'oscBFine': 0.0, 'oscBLevel': .7, 'oscBP1': .5, 'oscBP2': .5, 'oscBP3': 0.0,
    'oscBTable': 0, 'oscBSync': 0,
    'oscCModel': 0, 'oscCOct': 0, 'oscCSemi': 0, 'oscCFine': 0.0, 'oscCLevel': .7, 'oscCP1': .5, 'oscCP2': .5, 'oscCP3': 0.0,
    'oscCTable': 0, 'oscCSync': 0,
    'ringAB': 0.0, 'fmCB': 0.0,
    'filter2On': 0, 'filter2Type': 0, 'filterRouting': 0, 'cutoff2Hz': 2000.0, 'resonance2Q': .85,
    'filter2EnvAmt': 0.0, 'filter2KeyTrack': .5,
    'shaperType': 0, 'shaperDrive': .3,
    'ampEnvMode': 0, 'ampAtkShape': 1, 'ampDecShape': 0, 'ampRelShape': 0,
    'filtEnvMode': 0, 'filtAtkShape': 1, 'filtDecShape': 0, 'filtRelShape': 0,
}
vp.LAYER.update(V38)
vp.LFO.update({'deform': 0.0, 'unipolar': False, 'startPhase': 0.0, 'randomStart': False})

# Model / filter / shaper ids (engine order, see src/core/StageTypes.h).
OFF, CLASSIC, SINE, WT, FM, STRING, NOISE, SUPER = range(8)
LP12, HP12, BP12, NOTCH, LADDER, OTA, LP24, HP24, BP24, K35LP, K35HP, DIODE, COMBP, COMBN, VOWEL = range(15)
SOFT, HARD, ASYM, SINESH, FOLD, DIGITAL, FUZZ, RECT = range(1, 9)
CH1, CH2, PH1, PH2, ECHO = range(5)
# Factory wavetables (0-47) and the bundled Surge selection (48-75).
T_SAW, T_BELL, T_GLASS, T_VOWEL_A, T_PIANO_TINE, T_VIBES = 3, 5, 8, 9, 45, 42
S = {n: 48 + i for i, n in enumerate([
    'Sine To Sawtooth', 'Sine To Square', 'Tri-Saw', 'Formants', 'Several Formants', 'PWM', 'Saw Sync', 'Sawtooth Reso',
    'Sine PD HQ', 'Sine FM 2x HQ', 'Sweepy', 'Multi Bandpass Sweep', 'Saw CS-80', 'Primes', 'Pulse Synced 50%', 'Phasey 1',
    'Cello', 'Choir Formant', 'Vocal O Formant 1', 'Digi Organ 2', 'Guitar Electric 1', 'Mallets 1', 'Piano 1',
    'Music Box 1', 'Koto 1', 'Pizz 1', 'Vocal Choir 1', 'New Bell'])}


def ratio(r: float) -> float:
    """FM oscillator RATIO knob (0..1) for a modulator ratio .25..12."""
    return round((r - .25) / 11.75, 4)


def L(**kw):
    """Subtractive / wavetable layer with neutral v38 defaults (filter LP12 open, no drift)."""
    base = dict(filterType=LP12, cutoffHz=12000.0, resonanceQ=.8, velToCutoff=.2, velToAmp=.8, analog=.1)
    base.update(kw)
    return vp.layer(**base)


def lfo(**kw):
    return vp.lfo(**kw)


def dx7(title, cart, index, inspiration, **kw):
    entry = ep.dx7_patch(title, cart, index, inspiration, **kw)
    return entry


BANK: dict[int, dict] = {}


def put(pid, name, cat, insp, layers, **kw):
    BANK[pid] = vp.patch(name, cat, insp, layers, **kw)


# ------------------------------------------------------------------ thematic slots
put(7, 'FM · Growl Bass', 'BASS', 'saw + FM oscillator through a resonant ladder and an asymmetric shaper', [
    L(octave=-1, waveType=0, oscALevel=.6, oscBModel=FM, oscBLevel=.8, oscBP1=ratio(1), oscBP2=.45, oscBP3=.3,
      filterType=LADDER, cutoffHz=700, resonanceQ=3.0, filterEnvAmt=.55, filtAttackSec=.002, filtDecaySec=.28,
      filtSustainLvl=.2, shaperType=ASYM, shaperDrive=.35, attackSec=.002, decaySec=.6, sustainLevel=.8,
      releaseSec=.12, volume=.8)], mono=(True, .03))
put(15, 'Supersaw · Trance Lead', 'LEADS', 'seven detuned saws with an octave saw, 24 dB filter', [
    L(oscALevel=0.0, oscBModel=SUPER, oscBLevel=1.0, oscBP1=.45, oscBP2=.7, oscCModel=CLASSIC, oscCOct=1, oscCLevel=.3,
      filterType=LP24, cutoffHz=6000, resonanceQ=1.4, filterEnvAmt=.25, filtDecaySec=.6, shaperType=SOFT, shaperDrive=.25,
      attackSec=.004, decaySec=.8, sustainLevel=.85, releaseSec=.35, volume=.75,
      fx={CH2: {'mix': .3, 'rateHz': .4, 'depth': .5}})], reverb=.22, delay=(375, .3, .16))
put(22, 'Wavetable · Formant Pad', 'PADS', 'Surge choir-formant table, vowel filter in series', [
    L(synthesisType=2, wavetableIdx=S['Choir Formant'], wavetableMorph=.3, oscBModel=SINE, oscBOct=1, oscBLevel=.25, oscBP1=0.0,
      cutoffHz=4200, filter2On=1, filter2Type=VOWEL, cutoff2Hz=900, resonance2Q=2.5, attackSec=1.1, decaySec=2.0,
      sustainLevel=.85, releaseSec=2.6, unisonVoices=2, unisonDetune=9, volume=.85,
      fx={CH2: {'mix': .4, 'rateHz': .3, 'depth': .6}})],
    lfos=[lfo(waveType=0, rateHz=.18, depth=.6, destCutoff=900)], reverb=.4)
put(24, 'Comb · Dark Drone Pad', 'PADS', 'saw and S&H noise through a tuned comb, then a 24 dB low-pass', [
    L(waveType=0, oscBModel=NOISE, oscBLevel=.3, oscBP1=.85, oscBP2=.3, filterType=COMBP, cutoffHz=130, resonanceQ=9.0,
      filterKeyTrack=1.0, filter2On=1, filter2Type=LP24, cutoff2Hz=1600, resonance2Q=1.2, attackSec=2.2, decaySec=3.0,
      sustainLevel=.9, releaseSec=4.0, volume=.8, analog=.3)],
    lfos=[lfo(waveType=5, rateHz=.12, depth=.7, destCutoff=60)], reverb=.45)
put(41, 'Wavetable · Tine Piano', 'KEYS', 'Surge sampled piano table with a mallet attack and velocity brightness', [
    L(synthesisType=2, wavetableIdx=S['Piano 1'], wavetableMorph=.15, cutoffHz=5200, filterEnvAmt=.35, filtDecaySec=1.2,
      filtSustainLvl=.2, velToCutoff=.55, transientType=1, transientLevel=.35, transientDecay=.05, transientTone=.7,
      attackSec=.002, decaySec=2.6, sustainLevel=.18, releaseSec=.6, volume=.85,
      fx={CH1: {'mix': .3, 'rateHz': .6, 'depth': .4}})], reverb=.2)
put(45, 'FM · Wurli Bark', 'KEYS', 'FM oscillator and an asymmetric shaper that barks with velocity', [
    L(oscALevel=0.0, oscBModel=FM, oscBLevel=.9, oscBP1=ratio(1), oscBP2=.35, oscBP3=.15, oscCModel=SINE, oscCOct=1,
      oscCLevel=.2, oscCP1=0.0, cutoffHz=3600, filterEnvAmt=.4, filtDecaySec=.5, filtSustainLvl=.3, velToCutoff=.6,
      shaperType=ASYM, shaperDrive=.4, attackSec=.002, decaySec=1.5, sustainLevel=.4, releaseSec=.35, volume=.8,
      fx={PH1: {'mix': .25, 'rateHz': .4, 'depth': .5}})], reverb=.15)
put(49, 'FM · Glass Bells', 'BELLS', 'inharmonic FM ratio 3.5 with a two-octave sine shimmer, digital contour', [
    L(oscALevel=0.0, oscBModel=FM, oscBLevel=.9, oscBP1=ratio(3.5), oscBP2=.4, oscCModel=SINE, oscCOct=2, oscCLevel=.25,
      oscCP1=0.0, cutoffHz=12000, ampEnvMode=1, ampDecShape=0, ampRelShape=0, attackSec=.001, decaySec=4.0,
      sustainLevel=0.0, releaseSec=2.5, volume=.8)], reverb=.4, delay=(420, .3, .15))
put(50, 'Comb · Tubular Bells', 'BELLS', 'sine plus FM through a key-tracked comb filter (metallic resonance)', [
    L(waveType=3, oscALevel=.6, oscBModel=FM, oscBLevel=.6, oscBP1=ratio(2.76), oscBP2=.3, filterType=COMBP,
      cutoffHz=523, resonanceQ=10.0, filterKeyTrack=1.0, filter2On=1, filter2Type=LP12, cutoff2Hz=7000,
      ampEnvMode=1, attackSec=.001, decaySec=5.0, sustainLevel=0.0, releaseSec=3.0, volume=.75)], reverb=.45)
put(52, 'String · Marimba', 'BELLS', 'Karplus-Strong bar with a short decay and a mallet', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.3, oscBP2=.35, cutoffHz=4200, transientType=1,
      transientLevel=.4, transientDecay=.03, transientTone=.5, attackSec=.001, decaySec=1.0, sustainLevel=0.0,
      releaseSec=.4, volume=.9)], reverb=.2)
put(53, 'String · Kalimba', 'BELLS', 'plucked tine: string model plus a high sine partial', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.55, oscBP2=.7, oscCModel=SINE, oscCOct=2, oscCLevel=.15,
      oscCP1=0.0, cutoffHz=8000, transientType=1, transientLevel=.3, transientDecay=.02, transientTone=.8,
      attackSec=.001, decaySec=.9, sustainLevel=0.0, releaseSec=.5, volume=.9)], reverb=.25)
put(55, 'Wavetable · Music Box', 'BELLS', 'Surge music-box table with a two-octave sine', [
    L(synthesisType=2, wavetableIdx=S['Music Box 1'], wavetableMorph=.1, oscBModel=SINE, oscBOct=2, oscBLevel=.2,
      oscBP1=0.0, ampEnvMode=1, attackSec=.001, decaySec=2.5, sustainLevel=0.0, releaseSec=1.6, volume=.85)],
    reverb=.35, delay=(330, .25, .12))
put(56, 'Ring · Gamelan Bells', 'BELLS', 'ring modulation of two sines a detuned fourth apart, FM sparkle', [
    L(waveType=3, oscBModel=SINE, oscBSemi=5, oscBFine=23, oscBLevel=0.0, oscBP1=0.0, ringAB=.85, oscCModel=FM,
      oscCLevel=.2, oscCP1=ratio(2.4), oscCP2=.3, ampEnvMode=1, attackSec=.001, decaySec=3.2, sustainLevel=0.0,
      releaseSec=2.0, volume=.85)], reverb=.4)
put(59, 'Koto · String Pluck', 'PLUCKS', 'Surge koto table and a bright Karplus string', [
    L(synthesisType=2, wavetableIdx=S['Koto 1'], wavetableMorph=.4, oscALevel=.5, oscBModel=STRING, oscBLevel=.7,
      oscBP1=.5, oscBP2=.8, cutoffHz=6000, attackSec=.001, decaySec=1.2, sustainLevel=0.0, releaseSec=.5, volume=.85)],
    reverb=.25)
put(74, 'Vowel · Tape Choir', 'CHOIR', 'Surge vocal-choir table through the VOWEL filter, slow ensemble', [
    L(synthesisType=2, wavetableIdx=S['Vocal Choir 1'], wavetableMorph=.5, filterType=VOWEL, cutoffHz=900, resonanceQ=2.0,
      attackSec=.35, decaySec=1.5, sustainLevel=.9, releaseSec=1.4, unisonVoices=3, unisonDetune=8, volume=.9,
      fx={CH2: {'mix': .45, 'rateHz': .35, 'depth': .6}})],
    lfos=[lfo(waveType=0, rateHz=.25, depth=.4, destCutoff=150)], reverb=.35)
put(79, 'Formant · Space Voices', 'CHOIR', 'Surge O-formant table, octave sine and a breathing filter', [
    L(synthesisType=2, wavetableIdx=S['Vocal O Formant 1'], wavetableMorph=.35, oscBModel=SINE, oscBOct=1, oscBLevel=.2,
      oscBP1=0.0, cutoffHz=3000, resonanceQ=1.4, attackSec=1.0, decaySec=2.0, sustainLevel=.85, releaseSec=3.0,
      unisonVoices=2, unisonDetune=7, volume=.9)],
    lfos=[lfo(waveType=0, rateHz=.15, depth=.8, destCutoff=1200)], reverb=.5, delay=(500, .35, .2))
put(132, 'Prophet-5 · Poly-Mod Bell', 'PROPHET-5', 'OSC C phase-modulates the OSC B sine (poly-mod), OTA low-pass', [
    L(oscALevel=0.0, oscBModel=SINE, oscBLevel=1.0, oscBP1=0.0, oscCModel=CLASSIC, oscCSemi=7, oscCOct=1, oscCLevel=.0,
      fmCB=.7, filterType=OTA, cutoffHz=4200, filterEnvAmt=.3, filtDecaySec=1.5, filtSustainLvl=.1,
      attackSec=.002, decaySec=2.5, sustainLevel=.1, releaseSec=1.2, volume=.8, analog=.25)], reverb=.3)

# ------------------------------------------------------------------ WAVETABLE (D-50-era digital textures)
WTC = 'WAVETABLE'
put(97, 'Fantasia · Bell Pad', WTC, 'bell table attack over a soft supersaw pad', [
    L(synthesisType=2, wavetableIdx=S['New Bell'], wavetableMorph=.3, oscBModel=SUPER, oscBLevel=.4, oscBP1=.25, oscBP2=.5,
      cutoffHz=7000, attackSec=.25, decaySec=2.0, sustainLevel=.75, releaseSec=3.0, volume=.8,
      fx={CH2: {'mix': .45, 'rateHz': .5, 'depth': .55}})], reverb=.35, delay=(375, .35, .18))
put(98, 'Breath · Choir Pad', WTC, 'choir-formant table, breath noise and a vowel filter', [
    L(synthesisType=2, wavetableIdx=S['Choir Formant'], wavetableMorph=.45, oscBModel=NOISE, oscBLevel=.15, oscBP1=.2,
      oscBP2=.6, filterType=VOWEL, cutoffHz=700, resonanceQ=2.5, attackSec=.6, decaySec=1.5, sustainLevel=.9,
      releaseSec=2.5, unisonVoices=2, unisonDetune=6, volume=.9)], reverb=.4)
put(99, 'Staccato · Heaven', WTC, 'mallet table with a saw body and a short filter snap', [
    L(synthesisType=2, wavetableIdx=S['Mallets 1'], oscBModel=CLASSIC, oscBLevel=.3, cutoffHz=6000, filterEnvAmt=.4,
      filtDecaySec=.3, filtSustainLvl=.3, attackSec=.002, decaySec=.4, sustainLevel=.45, releaseSec=1.2, volume=.8,
      fx={CH1: {'mix': .35, 'rateHz': .7, 'depth': .4}})], reverb=.35, delay=(300, .35, .2))
put(100, 'Digital · Dance Pluck', WTC, 'sync-saw table through a resonant ladder with a fast envelope', [
    L(synthesisType=2, wavetableIdx=S['Saw Sync'], wavetableMorph=.6, filterType=LADDER, cutoffHz=1400, resonanceQ=4.0,
      filterEnvAmt=.7, filtAttackSec=.001, filtDecaySec=.22, filtSustainLvl=.0, attackSec=.001, decaySec=.35,
      sustainLevel=.3, releaseSec=.25, volume=.85)], delay=(250, .4, .22), reverb=.15)
put(101, 'Glass · Voices', WTC, 'vocal-choir table with a glassy FM layer', [
    L(synthesisType=2, wavetableIdx=S['Vocal Choir 1'], wavetableMorph=.7, oscBModel=FM, oscBLevel=.25, oscBP1=ratio(3),
      oscBP2=.2, cutoffHz=6500, attackSec=.4, decaySec=2.0, sustainLevel=.85, releaseSec=2.5, volume=.85,
      fx={CH2: {'mix': .4, 'rateHz': .3, 'depth': .5}})], reverb=.45)
put(102, 'Pizzicato · Strings', WTC, 'Surge pizzicato table, short and dry', [
    L(synthesisType=2, wavetableIdx=S['Pizz 1'], wavetableMorph=.3, cutoffHz=5000, filterEnvAmt=.3, filtDecaySec=.2,
      attackSec=.001, decaySec=.35, sustainLevel=0.0, releaseSec=.3, volume=.9)], reverb=.3)
put(103, 'Soundtrack · Pad', WTC, 'sweeping table, soft supersaw and a slowly moving 24 dB filter', [
    L(synthesisType=2, wavetableIdx=S['Sweepy'], wavetableMorph=.2, oscBModel=SUPER, oscBLevel=.35, oscBP1=.2, oscBP2=.5,
      filterType=LP24, cutoffHz=2400, resonanceQ=2.0, shaperType=SOFT, shaperDrive=.2, attackSec=1.5, decaySec=3.0,
      sustainLevel=.9, releaseSec=4.0, volume=.85)],
    lfos=[lfo(waveType=0, rateHz=.08, depth=.8, destCutoff=1500)], reverb=.5)
put(104, 'Guitar · Atmosphere', WTC, 'electric-guitar table and a ringing Karplus string', [
    L(synthesisType=2, wavetableIdx=S['Guitar Electric 1'], wavetableMorph=.25, oscALevel=.6, oscBModel=STRING,
      oscBLevel=.6, oscBP1=.7, oscBP2=.6, cutoffHz=5000, attackSec=.002, decaySec=2.0, sustainLevel=.3, releaseSec=2.0,
      volume=.85, fx={CH2: {'mix': .4, 'rateHz': .3, 'depth': .5}})], reverb=.45, delay=(450, .4, .2))

# ------------------------------------------------------------------ DX7 (real voices, msfa)
for pid, (title, cart, idx, insp) in {
    105: ('E.Piano 13', 'SynprezFM_04', 4, 'bright FM electric piano'),
    106: ('T-E.Piano', 'SynprezFM_03', 29, 'tine electric piano'),
    107: ('Tight Bass', 'SynprezFM_07', 4, 'tight FM bass'),
    108: ('OB8 Brass', 'SynprezFM_01', 14, 'analog-style FM brass'),
    109: ('Tubular Bells', 'SynprezFM_01', 5, 'FM tubular bells'),
    110: ('Cowimba', 'SynprezFM_06', 28, 'FM marimba / cowbell hybrid'),
    111: ('Power Clav', 'SynprezFM_02', 28, 'punchy FM clavinet'),
    112: ('Dyna Strings', 'SynprezFM_06', 7, 'FM string ensemble'),
}.items():
    entry = ep.dx7_patch(title, cart, idx, insp)
    entry['category'] = 'DX7 FM'
    BANK[pid] = entry

# ------------------------------------------------------------------ MODERN (v38 showcase)
MOD = 'MODERN'
put(169, 'Diode · Acid Line', MOD, 'saw into the diode ladder, accent-like envelope and asymmetric drive', [
    L(waveType=0, filterType=DIODE, cutoffHz=520, resonanceQ=9.0, filterEnvAmt=.8, filtAttackSec=.001, filtDecaySec=.25,
      filtSustainLvl=0.0, shaperType=ASYM, shaperDrive=.35, attackSec=.002, decaySec=.4, sustainLevel=.7, releaseSec=.08,
      volume=.85)], mono=(True, .06), delay=(375, .3, .14))
put(170, 'K35 · Screamer Lead', MOD, 'double saw through the K35 low-pass and a fuzz stage', [
    L(waveType=0, oscBModel=CLASSIC, oscBLevel=.7, oscBP1=.9, oscBP2=.3, oscBFine=8, filterType=K35LP, cutoffHz=2400,
      resonanceQ=8.0, filterEnvAmt=.4, filtDecaySec=.5, shaperType=FUZZ, shaperDrive=.3, attackSec=.003, decaySec=.6,
      sustainLevel=.85, releaseSec=.25, volume=.75)], mono=(True, .05), delay=(320, .35, .18), reverb=.15)
put(171, 'Fold · Sine Bass', MOD, 'folded sine with a sub sine, 24 dB low-pass', [
    L(oscALevel=0.0, oscBModel=SINE, oscBOct=-1, oscBLevel=1.0, oscBP1=0.0, oscBP3=.4, oscCModel=SINE, oscCOct=-2,
      oscCLevel=.5, oscCP1=0.0, filterType=LP24, cutoffHz=1800, filterEnvAmt=.3, filtDecaySec=.3, attackSec=.002,
      decaySec=.6, sustainLevel=.7, releaseSec=.15, volume=.85)], mono=(True, 0.0))
put(172, 'Karplus · Steel Guitar', MOD, 'plucked Karplus-Strong string with a soft saturation', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.75, oscBP2=.75, cutoffHz=7000, shaperType=SOFT,
      shaperDrive=.2, attackSec=.001, decaySec=3.0, sustainLevel=0.0, releaseSec=.6, volume=.9)], reverb=.25)
put(173, 'Bowed · String Drone', MOD, 'sustained string model with a continuous bow exciter and vibrato', [
    L(oscALevel=0.0, oscBModel=STRING, oscBLevel=1.0, oscBP1=.98, oscBP2=.5, oscBP3=.6, cutoffHz=3200, attackSec=.4,
      decaySec=1.0, sustainLevel=1.0, releaseSec=1.5, volume=.9)],
    lfos=[lfo(waveType=0, rateHz=5.2, depth=1.0, destPitch=8, delaySec=.4, fadeSec=.8)], reverb=.35)
put(174, 'Supersaw · Hoover', MOD, 'wide supersaw over a sub saw, gliding', [
    L(waveType=0, octave=-1, oscALevel=.5, oscBModel=SUPER, oscBLevel=1.0, oscBP1=.8, oscBP2=.8, filterType=LP24,
      cutoffHz=4500, resonanceQ=2.0, attackSec=.01, decaySec=.8, sustainLevel=.9, releaseSec=.4, volume=.75)],
    mono=(False, .08), reverb=.2)
put(175, 'Comb · Pluck Bells', MOD, 'saw through a key-tracked comb, then a 12 dB low-pass', [
    L(waveType=0, filterType=COMBP, cutoffHz=523, resonanceQ=10.0, filterKeyTrack=1.0, filter2On=1, filter2Type=LP12,
      cutoff2Hz=5000, ampEnvMode=1, attackSec=.001, decaySec=.9, sustainLevel=0.0, releaseSec=.8, volume=.8)],
    reverb=.3, delay=(375, .3, .15))
put(176, 'Vowel · Talking Lead', MOD, 'saw + pulse through the vowel filter swept by an LFO', [
    L(waveType=0, oscBModel=CLASSIC, oscBLevel=.6, oscBP1=0.0, oscBP2=.3, filterType=VOWEL, cutoffHz=600, resonanceQ=4.0,
      attackSec=.01, decaySec=.6, sustainLevel=.9, releaseSec=.3, volume=.8)],
    lfos=[lfo(waveType=1, rateHz=.6, depth=1.0, destCutoff=600)], mono=(True, .04), reverb=.15)
put(177, 'Noise · Wind Sweep', MOD, 'S&H noise through a resonant BP24 moved by smooth random', [
    L(oscALevel=0.0, oscBModel=NOISE, oscBLevel=1.0, oscBP1=.2, oscBP2=.9, filterType=BP24, cutoffHz=1200, resonanceQ=8.0,
      attackSec=1.5, decaySec=2.0, sustainLevel=1.0, releaseSec=3.0, volume=.9)],
    lfos=[lfo(waveType=5, rateHz=.25, depth=1.0, destCutoff=2500)], reverb=.5)
put(178, 'Bitcrush · Digital Keys', MOD, 'primes table through the DIGITAL shaper', [
    L(synthesisType=2, wavetableIdx=S['Primes'], wavetableMorph=.5, shaperType=DIGITAL, shaperDrive=.6, cutoffHz=6000,
      filterEnvAmt=.3, filtDecaySec=.4, attackSec=.002, decaySec=.8, sustainLevel=.4, releaseSec=.3, volume=.75)],
    delay=(250, .3, .15))
put(179, 'Dual Filter · Motion Pad', MOD, 'PWM ensemble through LP12 and BP24 in parallel', [
    L(waveType=21, cutoffHz=1500, resonanceQ=3.0, filter2On=1, filter2Type=BP24, cutoff2Hz=3000, resonance2Q=5.0,
      filterRouting=1, attackSec=.8, decaySec=2.0, sustainLevel=.85, releaseSec=2.5, unisonVoices=2, unisonDetune=10,
      volume=.85)],
    lfos=[lfo(waveType=0, rateHz=.15, depth=1.0, destCutoff=900)], reverb=.4)
put(180, 'Sync · Sweep Lead', MOD, 'OSC B hard-synced a fifth and an octave above OSC A', [
    L(waveType=0, oscALevel=.3, oscBModel=CLASSIC, oscBLevel=.9, oscBOct=1, oscBSemi=7, oscBSync=1, filterType=LP24,
      cutoffHz=5000, filterEnvAmt=.4, filtDecaySec=.5, attackSec=.003, decaySec=.6, sustainLevel=.85, releaseSec=.3,
      volume=.75)], mono=(True, .04), delay=(300, .3, .15), reverb=.15)
put(181, 'Ring · Metal Bell', MOD, 'sine ring-modulated by a detuned major seventh, FM overtone', [
    L(waveType=3, oscBModel=SINE, oscBSemi=11, oscBFine=37, oscBLevel=0.0, oscBP1=0.0, ringAB=1.0, oscCModel=FM,
      oscCLevel=.2, oscCP1=ratio(7), oscCP2=.3, ampEnvMode=1, attackSec=.001, decaySec=3.5, sustainLevel=0.0,
      releaseSec=2.0, volume=.85)], reverb=.4)
put(182, 'FM · Brass Stack', MOD, 'saw + FM oscillator, OTA filter with a brassy envelope', [
    L(waveType=0, oscALevel=.5, oscBModel=FM, oscBLevel=.6, oscBP1=ratio(1), oscBP2=.5, filterType=OTA, cutoffHz=1500,
      resonanceQ=1.2, filterEnvAmt=.7, filtAttackSec=.05, filtDecaySec=.4, filtSustainLvl=.5, attackSec=.04,
      decaySec=.8, sustainLevel=.85, releaseSec=.3, volume=.8, analog=.3)], reverb=.25)
put(183, 'Wavetable · Evolving Pad', MOD, 'Phasey table with the Sweepy table on OSC B, slow 24 dB filter', [
    L(synthesisType=2, wavetableIdx=S['Phasey 1'], wavetableMorph=.5, oscBModel=WT, oscBTable=S['Sweepy'], oscBLevel=.4,
      oscBP1=.7, oscBP2=.0, filterType=LP24, cutoffHz=3000, resonanceQ=1.5, attackSec=1.8, decaySec=3.0, sustainLevel=.9,
      releaseSec=4.0, unisonVoices=2, unisonDetune=10, volume=.85)],
    lfos=[lfo(waveType=0, rateHz=.1, depth=.7, destCutoff=1200)], reverb=.5)
put(184, 'Sub · Reese Bass', MOD, 'two saws a few cents apart and a sub sine, ladder and soft drive', [
    L(waveType=0, octave=-1, oscBModel=CLASSIC, oscBOct=0, oscBFine=14, oscBLevel=.9, oscCModel=SINE, oscCOct=-1,
      oscCLevel=.6, oscCP1=0.0, filterType=LADDER, cutoffHz=700, resonanceQ=2.0, filterEnvAmt=.3, filtDecaySec=.4,
      shaperType=SOFT, shaperDrive=.4, attackSec=.003, decaySec=.6, sustainLevel=.85, releaseSec=.15, volume=.8)],
    mono=(True, 0.0))

REPLACED = [7, 15, 22, 24, 41, 45, 49, 50, 52, 53, 55, 56, 59, 74, 79, *range(97, 113), 132, *range(169, 185)]
assert sorted(BANK) == sorted(REPLACED), sorted(set(REPLACED) ^ set(BANK))


def main():
    gains = {}
    if '--gains' in sys.argv:
        gains = {int(k): float(v) for k, v in json.loads(Path(sys.argv[sys.argv.index('--gains') + 1]).read_text()).items()}
    names = {}
    for pid, entry in sorted(BANK.items()):
        params = copy.deepcopy(entry['params'])
        params['synthPresetId'] = pid
        old = json.loads((FACTORY / f'{pid:03d}.json').read_text(encoding='utf8'))
        prev_gain = old.get('params', {}).get('synthMasterVol', params['synthMasterVol']) if '--keep-levels' in sys.argv else None
        target = (prev_gain if prev_gain is not None else params['synthMasterVol']) * gains.get(pid, 1.0)
        params['synthMasterVol'] = round(min(1.2, max(.2, target)), 3)
        rest = target / params['synthMasterVol']
        if abs(rest - 1.0) > 1e-3:
            for lay in params['layers']:
                if lay['enabled']:
                    lay['volume'] = round(min(1.5, lay['volume'] * rest), 3)
        doc = {'factoryId': pid, 'name': entry['name'], 'category': entry['category'],
               'inspiration': entry['inspiration'], 'originalDesign': True, 'params': params}
        (FACTORY / f'{pid:03d}.json').write_text(json.dumps(doc, indent=1, ensure_ascii=False), encoding='utf8')
        names[pid] = (entry['name'], entry['category'])
    text = CATALOG.read_text(encoding='utf8')
    m = re.search(r'export const SYNTH_FACTORY: readonly FactoryPatch\[\] = (\[.*?\]);\n', text, re.S)
    cat = json.loads(m.group(1))
    for p in cat:
        if p['id'] in names:
            p['name'], p['category'] = names[p['id']]
    text = text.replace(m.group(1), json.dumps(cat, ensure_ascii=False, separators=(',', ':')))
    m = re.search(r'export const SYNTH_FACTORY_CATEGORIES: readonly string\[\] = (\[.*?\]);', text)
    used = []
    for p in cat:
        if p['category'] not in used:
            used.append(p['category'])
    text = text.replace(m.group(1), json.dumps(used, ensure_ascii=False))
    text = re.sub(r'^// v32\.3 factory bank:.*$',
                  '// v38 factory bank: 96 designs + 48 vintage + 24 DX7 + 16 MODERN; the patches of the removed engines '
                  '(FM 2-OP, FM4, LA HYBRID, LA32) were redesigned by tools/build_v38_presets.py.', text, count=1, flags=re.M)
    CATALOG.write_text(text, encoding='utf8')
    print(f'wrote {len(BANK)} presets and updated the catalogue')


if __name__ == '__main__':
    main()
