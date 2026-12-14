// v40 rack MIXER: the CANAL → SLOT sends shown as an analog console. One channel strip per
// source of the rack (piano layers 1-5, synth layers A-D, or the three module buses of the
// MASTER rack): ON, GAIN, one SEND knob per rack slot (labelled with the slot's effect), PAN and
// a volume FADER with the channel's meter. The fader is the layer volume (same parameter as
// the module editor); sends stay post-inserts, as the engine runs them.
// The ORGAN rack has a single source: it has no mixer, each slot shows its own SEND knob.
import { type ReactNode } from 'react';
import { SYNTH_ENGINE_IDS, SYNTH_ENGINE_LABELS } from '../../data/constants';
import { STUDIO_SLOTS, isShimmer, type StudioRack } from '../../data/studio';
import { useEngine } from '../../store/hooks';
import { ParamKnob } from '../../ui/Knob';
import { ParamFader, ParamToggle, useParamOn } from '../../ui/controls';
import { LevelMeter } from '../../ui/LevelMeter';
import { cleanName } from '../shared/PianoLayers';

/** Short effect names for the SEND labels of a narrow strip. */
const SHORT = ['—', 'CHORUS', 'PHASER', 'TREMOLO', 'FLANGER', 'DELAY', 'REVERB', 'DRIVE', 'AUTOPAN', 'COMP', 'CRUSH', 'WIDTH', 'EQ'];

interface StripDef {
  key: string; name: string; sound: string; source: number;
  on?: string; gain?: string; pan?: string; volume: string;
  meter: (s: unknown) => number;
}

type Live = { sourcePeaks?: number[]; modulePeaks?: number[]; pianoLayers?: { name?: string; sourcePath?: string }[]; params?: Record<string, unknown> };

function useStrips(rack: number): StripDef[] {
  const pianoNames = useEngine(s => (s as Live | undefined)?.pianoLayers?.map(l => (l?.sourcePath ? cleanName(l.name) : '')).join('\u0001') ?? '');
  const synthTypes = useEngine(s => ((s as Live | undefined)?.params?.synthLayers as { synthesisType?: number }[] | undefined)?.map(l => l?.synthesisType ?? 0).join(',') ?? '');
  if (rack === 0) {
    const names = pianoNames.split('\u0001');
    return Array.from({ length: 5 }, (_, i) => ({
      key: `p${i}`, name: `CAPA ${i + 1}`, sound: names[i] || 'SIN MUESTRA', source: i,
      on: `pianoLayerEnabled${i}`, gain: `pianoSample${i}Gain`, pan: `pianoSample${i}Pan`, volume: `pianoLayerVol${i}`,
      meter: s => (s as Live | undefined)?.sourcePeaks?.[i] ?? 0,
    }));
  }
  if (rack === 1) {
    const types = synthTypes.split(',').map(Number);
    return Array.from({ length: 4 }, (_, i) => ({
      key: `s${i}`, name: `CAPA ${'ABCD'[i]}`, sound: SYNTH_ENGINE_LABELS[SYNTH_ENGINE_IDS.indexOf(types[i] ?? 0)] ?? 'SUSTRACTIVA', source: i,
      on: `L${i + 1}_en`, gain: `L${i + 1}_gain`, pan: `L${i + 1}_pan`, volume: `L${i + 1}_vol`,
      meter: s => (s as Live | undefined)?.sourcePeaks?.[5 + i] ?? 0,
    }));
  }
  // MASTER rack: the three module buses (after their own racks).
  return [
    { key: 'piano', name: 'PIANO', sound: 'BUS', source: 0, on: 'pianoEnabled', pan: 'pianoPan', volume: 'pianoVolume', meter: s => (s as Live | undefined)?.modulePeaks?.[0] ?? 0 },
    { key: 'synth', name: 'SYNTH', sound: 'BUS', source: 1, on: 'synthEnabled', gain: 'synthOutGainDb', pan: 'synthPan', volume: 'synthMasterVol', meter: s => (s as Live | undefined)?.modulePeaks?.[1] ?? 0 },
    { key: 'organ', name: 'ORGAN', sound: 'BUS', source: 2, on: 'organEnabled', pan: 'organPan', volume: 'organVolume', meter: s => (s as Live | undefined)?.modulePeaks?.[2] ?? 0 },
  ];
}

function StripMeter({ strip }: { strip: StripDef }) {
  const v = useEngine(s => strip.meter(s));
  return <LevelMeter value={v} vertical compact title={`${strip.name}: pico de salida en dBFS`} />;
}

const slotLabel = (cfg: StudioRack, slot: number) => {
  const s = cfg.slots[slot];
  const type = s?.type ?? 0;
  return `${slot + 1} ${s && isShimmer(s) ? 'SHIMMER' : SHORT[type] ?? '—'}`;
};

function Section({ title, children, className = '' }: { title: string; children: ReactNode; className?: string }) {
  return <div className={`mix-strip__sec ${className}`}><span className="mix-strip__sec-title">{title}</span>{children}</div>;
}

function Strip({ rack, strip, cfg }: { rack: number; strip: StripDef; cfg: StudioRack }) {
  const on = useParamOn(strip.on);
  return (
    <section className={`mix-strip${on ? '' : ' is-section-off'}`} aria-label={`Canal ${strip.name}`}>
      <header className="mix-strip__head section-keep">
        <b>{strip.name}</b>
        <small title={strip.sound}>{strip.sound}</small>
      </header>
      <div className="mix-strip__top section-keep">
        {strip.on && <ParamToggle id={strip.on} label="ON" small title={`Enciende o apaga ${strip.name}`} />}
        {strip.gain ? <ParamKnob id={strip.gain} label="GAIN" size="sm" /> : <span className="mix-strip__nogain">GAIN —</span>}
      </div>
      <Section title="ENVÍOS" className="mix-strip__sends">
        {Array.from({ length: STUDIO_SLOTS }, (_, slot) => {
          const s = cfg.slots[slot];
          const live = !!s && s.type !== 0 && s.enabled;
          return (
            <div key={slot} className={`mix-send${live ? '' : ' is-idle'}`} title={live ? `Envío al slot ${slot + 1}` : `Slot ${slot + 1} vacío o apagado`}>
              <ParamKnob id={`studioSend${rack}_${strip.source}_${slot}`} label={slotLabel(cfg, slot)} size="sm" />
            </div>
          );
        })}
      </Section>
      {strip.pan && <div className="mix-strip__pan"><ParamKnob id={strip.pan} label="PAN" size="sm" /></div>}
      <div className="mix-strip__fader">
        <ParamFader id={strip.volume} label="VOL" ladder />
        <StripMeter strip={strip} />
      </div>
    </section>
  );
}

export function RackMixer({ rack, cfg }: { rack: number; cfg: StudioRack }) {
  const strips = useStrips(rack);
  return (
    <div className="rack-mixer" data-rack={rack}>
      <p className="rack-mixer__hint">
        Cada canal manda su señal (después de sus inserts) a los 5 slots del rack con las perillas de <b>ENVÍOS</b>;
        el sonido directo sale siempre por el fader. Un envío a un slot vacío o apagado no suena.
      </p>
      <div className="rack-mixer__strips">
        {strips.map(strip => <Strip key={strip.key} rack={rack} strip={strip} cfg={cfg} />)}
      </div>
    </div>
  );
}
