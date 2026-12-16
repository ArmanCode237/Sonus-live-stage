// Effects: four studio racks (EQ + five insert slots + per-channel sends). v40: the sends are a
// MIXER view (RackMixer.tsx) on the piano, synth and master racks; the organ slots carry a SEND knob.
// v40 EFFECTS view: a CHAIN bar shows the signal order (EQ + 5 slots, drag to reorder, power per
// slot); empty slots shrink to a narrow column so the effects in use get the room.
import { useMemo, useState } from 'react';
import {
  FIELD_ENABLED, FIELD_TYPE, FIELD_VERSION, SHIMMER_ATMOSPHERE_VERSION, SHIMMER_FREEZE_PARAM, isShimmer, STUDIO_EQ_BANDS, STUDIO_RACKS, STUDIO_SLOTS, STUDIO_TYPES,
  optionIndex, optionValue, slotControls, slotField, slotOptions, slotValueText, type StudioRack, type StudioSlot,
} from '../../data/studio';
import { makeSpec, type ParamSpec } from '../../params/spec';
import { useEngine, useParam } from '../../store/hooks';
import { studioCommand, studioSet, useStudioValue } from '../../store/studio';
import { KnobView, ParamKnob } from '../../ui/Knob';
import { Btn, Row, Segmented, Select } from '../../ui/controls';
import { Link, useSearchParams } from 'react-router-dom';
import { EqScreen } from '../../ui/EqScreen';
import { FxEmblem } from '../../ui/FxEmblem';
import { slotEqModel, type EqModel } from '../../ui/eqResponse';
import { RackMixer } from './RackMixer';

const SECTIONS = STUDIO_RACKS.map(r => `${r} RACK`);
const SLOPES = [12, 24, 36, 48];

const specs = {
  norm: makeSpec('norm', 0, 1),
  gain: makeSpec('eqGain', -15, 15),
  trim: makeSpec('trimDb', -24, 24),
  freq: makeSpec('eqFreq', 30, 16000),
  q: makeSpec('eqQ', 0.3, 12),
  hp: makeSpec('eqHP', 20, 1000),
  lp: makeSpec('eqLP', 1000, 20000),
};

function RackKnob({ k, label, spec, engineValue, body, format, size = 'sm' }: {
  k: string; label: string; spec: ParamSpec; engineValue: number | undefined;
  body: (v: number) => Record<string, unknown>; format?: (v: number) => string; size?: 'sm' | 'md';
}) {
  const value = useStudioValue(k, engineValue);
  return <KnobView label={label} spec={spec} value={value} size={size} format={format} onChange={v => studioSet(k, body(v), v)} />;
}

/** Live rack EQ values (the knob being dragged wins over the engine echo). */
function useRackEqModel(rack: number, cfg: StudioRack): EqModel {
  const v = (s: string, e: number | undefined) => useStudioValue(`eq-${rack}-${s}`, e);
  const inDb = v('in', cfg.eqInputDb), outDb = v('out', cfg.eqOutputDb);
  const hp = v('hp', cfg.eqHighPass), lp = v('lp', cfg.eqLowPass);
  const bands = STUDIO_EQ_BANDS.map((_, b) => ({
    gainDb: v(`g${b}`, cfg.eqDb[b]) ?? 0, freqHz: v(`f${b}`, cfg.eqFreq[b]) ?? 1000, q: v(`q${b}`, cfg.eqQ[b]) ?? 1,
  }));
  return {
    enabled: cfg.eqEnabled, hpHz: hp, lpHz: lp, hpSlope: cfg.eqHighPassSlope, lpSlope: cfg.eqLowPassSlope,
    bands, gainDb: (inDb ?? 0) + (outDb ?? 0),
  };
}

/** PARAMETRIC EQ slot (type 12): its curve from the slot's normalized parameters. */
function SlotEqScreen({ rack, slot }: { rack: number; slot: number }) {
  const p = Array.from({ length: 15 }, (_, i) => useParam(`studioSlot${rack}_${slot}_p${i}`).value ?? 0);
  const key = p.join(',');
  const model = useMemo(() => slotEqModel(p), [key]); // eslint-disable-line react-hooks/exhaustive-deps
  return <EqScreen model={model} title={`SLOT ${slot + 1} · EQ`} className="eq-screen--slot" />;
}

function RackEq({ rack, cfg }: { rack: number; cfg: StudioRack }) {
  const k = (s: string) => `eq-${rack}-${s}`;
  const param = (field: number) => (v: number) => ({ op: 'eqParam', rack, field, value: v });
  const model = useRackEqModel(rack, cfg);
  return (
    <section className="rack-eq">
      <header className="rack-eq__head">
        <button type="button" className={`led-switch${cfg.eqEnabled ? ' is-on' : ''}`} aria-pressed={cfg.eqEnabled}
          aria-label="EQ del rack" onClick={() => studioCommand({ op: 'eqEnabled', rack, value: !cfg.eqEnabled })} />
        <h3>PARAMETRIC EQ</h3>
        <Select label="Posición del EQ en la cadena" value={cfg.eqPosition}
          options={Array.from({ length: STUDIO_SLOTS + 1 }, (_, i) => ({ value: i, label: i === 0 ? 'PRE · antes del slot 1' : i === STUDIO_SLOTS ? 'POST · después del slot 5' : `entre slot ${i} y ${i + 1}` }))}
          onChange={v => studioCommand({ op: 'eqParam', rack, field: 4, value: Number(v) })} />
      </header>
      <EqScreen model={model} title={`${STUDIO_RACKS[rack]} · PARAMETRIC EQ`} className="eq-screen--rack" />
      <div className="rack-eq__body">
        <div className="knobs">
          <RackKnob k={k('in')} label="INPUT" spec={specs.trim} engineValue={cfg.eqInputDb} body={param(2)} />
          <RackKnob k={k('hp')} label="HIGH PASS" spec={specs.hp} engineValue={cfg.eqHighPass} body={param(0)} />
        </div>
        <Segmented label="Pendiente HP" options={SLOPES.map(String)} values={SLOPES} value={cfg.eqHighPassSlope}
          onChange={v => studioCommand({ op: 'eqParam', rack, field: 15, value: v })} />
        {STUDIO_EQ_BANDS.map((name, b) => (
          <div key={name} className="eq-band">
            <span className="eq-band__name">{name}</span>
            <RackKnob k={k(`g${b}`)} label="GAIN" spec={specs.gain} engineValue={cfg.eqDb[b]} body={v => ({ op: 'eq', rack, band: b, value: v })} />
            <RackKnob k={k(`f${b}`)} label="FREQ" spec={specs.freq} engineValue={cfg.eqFreq[b]} body={param(5 + b)} />
            <RackKnob k={k(`q${b}`)} label="Q" spec={specs.q} engineValue={cfg.eqQ[b]} body={param(10 + b)} />
          </div>
        ))}
        <Segmented label="Pendiente LP" options={SLOPES.map(String)} values={SLOPES} value={cfg.eqLowPassSlope}
          onChange={v => studioCommand({ op: 'eqParam', rack, field: 16, value: v })} />
        <div className="knobs">
          <RackKnob k={k('lp')} label="LOW PASS" spec={specs.lp} engineValue={cfg.eqLowPass} body={param(1)} />
          <RackKnob k={k('out')} label="OUTPUT" spec={specs.trim} engineValue={cfg.eqOutputDb} body={param(3)} />
        </div>
      </div>
    </section>
  );
}

/** Shimmer Atmosphere v5 starting point: every voice / tank control set to a musical,
 *  ambient default (≈11 s decay, +12 st with a quiet +7 st, 184 ms grains, slow ±0.6 ms
 *  modulation, WET 60 % ≈ the dry level), FREEZE released. */
const SHIMMER_START: readonly [param: number, value: number][] = [
  [0, 0.6], [7, 0.70], [2, 0.55], [4, 0.8], [1, 0.45], [6, 0.75], [10, 0.2], [11, 0.35], [12, (2 + 0.01) / 5],
  [16, (7 + 24) / 48], [17, 0.30], [20, 0.80], [18, 0.85], [19, 0.5], [21, 0.5], [22, 0.65],
  [SHIMMER_FREEZE_PARAM, 0],
];
async function startShimmerV5(rack: number, slot: number): Promise<void> {
  for (const [p, v] of SHIMMER_START) if (!await studioCommand({ op: 'slot', rack, slot, field: slotField(p), value: v })) return;
  await studioCommand({ op: 'slot', rack, slot, field: FIELD_VERSION, value: SHIMMER_ATMOSPHERE_VERSION });
}

function SlotOptionSelect({ rack, slot, s, param, label, options }: { rack: number; slot: number; s: StudioSlot; param: number; label: string; options: readonly string[] }) {
  const change = async (index: number) => {
    const wasShimmer = isShimmer(s);
    if (!await studioCommand({ op: 'slot', rack, slot, field: slotField(param), value: optionValue(index, options.length) })) return;
    // Selecting SHIMMER in the algorithm list starts a fresh Atmosphere v5 shimmer.
    if (s.type === 6 && param === 5 && index === 3 && !wasShimmer) await startShimmerV5(rack, slot);
  };
  return (
    <label className="field">
      <span className="field__label">{label}</span>
      <Select label={label} value={optionIndex(s.params[param] ?? 0, options.length)}
        options={options.map((o, i) => ({ value: i, label: o }))} onChange={v => void change(Number(v))} />
    </label>
  );
}

function ShimmerControls({ rack, slot, s }: { rack: number; slot: number; s: StudioSlot }) {
  if (!isShimmer(s)) return null;
  if (s.version < SHIMMER_ATMOSPHERE_VERSION) {
    return (
      <div className="shimmer-upgrade">
        <p className="hint">Este shimmer usa un motor retirado y no suena. Configúralo de nuevo con Atmosphere v5.</p>
        <Btn small variant="primary" onClick={() => void startShimmerV5(rack, slot)}>NUEVO SHIMMER V5</Btn>
      </div>
    );
  }
  const frozen = (s.params[SHIMMER_FREEZE_PARAM] ?? 0) >= 0.5;
  return (
    <div className="shimmer-freeze">
      <Btn small led active={frozen} title="Mantiene la atmósfera indefinidamente; al soltar, la cola decae"
        onClick={() => studioCommand({ op: 'slot', rack, slot, field: slotField(SHIMMER_FREEZE_PARAM), value: frozen ? 0 : 1 })}>
        FREEZE
      </Btn>
      <span className="tag">ATMOSPHERE V5</span>
    </div>
  );
}

/** CSS key of a slot's effect (data-fx), e.g. "stereo-delay". */
const fxKey = (type: number) => (STUDIO_TYPES[type] ?? 'EMPTY').toLowerCase().replace(/[^a-z]+/g, '-');

function Slot({ rack, slot, s }: { rack: number; slot: number; s: StudioSlot }) {
  const controls = slotControls(s);
  const options = slotOptions(s);
  const setType = async (type: number) => {
    if (await studioCommand({ op: 'slot', rack, slot, field: FIELD_TYPE, value: type }) && type > 0)
      await studioCommand({ op: 'slot', rack, slot, field: FIELD_ENABLED, value: 1 });
  };
  const bypassed = s.type !== 0 && !s.enabled;
  return (
    <section id={`rack${rack}-slot${slot}`} className={`rack-slot${s.type === 0 ? ' is-empty' : ''}${s.enabled ? ' is-on' : ''}${bypassed ? ' is-section-off' : ''}`} data-fx={fxKey(s.type)}>
      <header className="rack-slot__head section-keep">
        <button type="button" className={`led-switch${s.enabled ? ' is-on' : ''}`} disabled={s.type === 0} aria-pressed={s.enabled}
          aria-label={`Slot ${slot + 1} activo`} onClick={() => studioCommand({ op: 'slot', rack, slot, field: FIELD_ENABLED, value: s.enabled ? 0 : 1 })} />
        <span className="rack-slot__num">{slot + 1}</span>
        <FxEmblem type={s.type} />
      </header>
      <Select label={`Efecto del slot ${slot + 1}`} value={s.type} className="rack-slot__type section-keep"
        options={STUDIO_TYPES.map((t, i) => ({ value: i, label: t }))} onChange={v => setType(Number(v))} />
      {rack === 2 && s.type !== 0 && (
        <div className="rack-slot__send" title="Cuánto del órgano entra a este efecto (el sonido directo sale siempre)">
          <ParamKnob id={`studioSend2_0_${slot}`} label="ENVÍO" size="sm" />
        </div>
      )}
      {options.map(o => <SlotOptionSelect key={o.param} rack={rack} slot={slot} s={s} param={o.param} label={o.label} options={o.options} />)}
      <ShimmerControls rack={rack} slot={slot} s={s} />
      {s.type === 12 && <SlotEqScreen rack={rack} slot={slot} />}
      <div className="knobs knobs--slot">
        {controls.map(([param, label, unit]) => (
          <ParamKnob key={param} id={`studioSlot${rack}_${slot}_p${param}`} label={label} size="sm"
            format={v => slotValueText(v, unit, s.type, param, s.version)} />
        ))}
      </div>
      {s.type === 0 && <p className="hint">Elige un efecto</p>}
    </section>
  );
}

/** Moves slot `from` to position `to` with adjacent swaps (the engine swaps settings and sends). */
async function moveSlot(rack: number, from: number, to: number): Promise<void> {
  const dir = Math.sign(to - from);
  for (let i = from; i !== to; i += dir) if (!await studioCommand({ op: 'swap', rack, slot: i, target: i + dir })) return;
}
const SLOT_DRAG_TYPE = 'application/x-live-stage-slot';

/** CHAIN: the rack's signal order at a glance. Drag a slot to reorder (Alt + ← / → from the
 *  keyboard), the LED bypasses it, a click jumps to its panel. */
function RackChain({ rack, cfg }: { rack: number; cfg: StudioRack }) {
  const [dragFrom, setDragFrom] = useState<number | null>(null);
  const [over, setOver] = useState<number | null>(null);
  const items: ({ eq: true } | { eq: false; slot: number })[] = [];
  cfg.slots.forEach((_, i) => { if (i === cfg.eqPosition) items.push({ eq: true }); items.push({ eq: false, slot: i }); });
  if (cfg.eqPosition >= STUDIO_SLOTS) items.push({ eq: true });
  const focusSlot = (slot: number) => {
    const el = document.getElementById(`rack${rack}-slot${slot}`);
    el?.scrollIntoView({ block: 'nearest', inline: 'nearest' });
    el?.querySelector<HTMLElement>('select')?.focus();
  };
  return (
    <ol className="rack-chain" aria-label="Cadena de efectos del rack (arrastra para reordenar)">
      <li className="rack-chain__io" aria-hidden="true">IN</li>
      {items.map(it => {
        if (it.eq) return (
          <li key="eq" className={`rack-chain__item rack-chain__item--eq${cfg.eqEnabled ? ' is-on' : ' is-off'}`} title="PARAMETRIC EQ del rack (su posición se elige en el panel EQ)">
            <span className="rack-chain__name">EQ</span>
          </li>
        );
        const { slot } = it;
        const s = cfg.slots[slot];
        const name = s.type === 0 ? 'VACÍO' : isShimmer(s) ? 'SHIMMER' : STUDIO_TYPES[s.type];
        return (
          <li key={slot} data-fx={fxKey(s.type)}
            className={`rack-chain__item${s.type === 0 ? ' is-empty' : s.enabled ? ' is-on' : ' is-off'}${dragFrom === slot ? ' is-dragging' : ''}${over === slot && dragFrom !== slot ? ' is-over' : ''}`}
            draggable onDragStart={e => { e.dataTransfer.setData(SLOT_DRAG_TYPE, String(slot)); e.dataTransfer.effectAllowed = 'move'; setDragFrom(slot); }}
            onDragEnd={() => { setDragFrom(null); setOver(null); }}
            onDragOver={e => { if (e.dataTransfer.types.includes(SLOT_DRAG_TYPE)) { e.preventDefault(); e.dataTransfer.dropEffect = 'move'; setOver(slot); } }}
            onDragLeave={() => setOver(o => (o === slot ? null : o))}
            onDrop={e => { const from = Number(e.dataTransfer.getData(SLOT_DRAG_TYPE)); e.preventDefault(); setDragFrom(null); setOver(null); if (Number.isInteger(from) && from !== slot) void moveSlot(rack, from, slot); }}>
            <button type="button" className={`led-switch${s.enabled ? ' is-on' : ''}`} disabled={s.type === 0} aria-pressed={s.enabled}
              aria-label={`Slot ${slot + 1} activo`} onClick={() => studioCommand({ op: 'slot', rack, slot, field: FIELD_ENABLED, value: s.enabled ? 0 : 1 })} />
            <button type="button" className="rack-chain__name" title={`Slot ${slot + 1}: ${name}. Arrastra para moverlo; Alt + ← / → también.`}
              onClick={() => focusSlot(slot)}
              onKeyDown={e => {
                if (!e.altKey || (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight')) return;
                e.preventDefault();
                const to = slot + (e.key === 'ArrowLeft' ? -1 : 1);
                if (to >= 0 && to < STUDIO_SLOTS) void moveSlot(rack, slot, to);
              }}>
              <span className="rack-chain__num">{slot + 1}</span>{name}
            </button>
          </li>
        );
      })}
      <li className="rack-chain__io" aria-hidden="true">OUT</li>
    </ol>
  );
}

export function RackView({ rack }: { rack: number }) {
  const racks = useEngine(s => s?.params?.studioRacks);
  const routing = useEngine(s => s?.params?.studioRoutingEnabled ?? true);
  const cfg = racks?.[rack];
  const [view, setView] = useState(0);
  if (!cfg) return <div className="view-loading">Esperando al motor…</div>;
  // v40: the ORGAN rack has one source: no mixer, every slot carries its own SEND knob.
  const mixer = rack !== 2;
  return (
    <div className="rack">
      <Row className="rack__bar">
        {mixer && <Segmented label="Vista del rack" options={['EFECTOS', 'MEZCLADORA']} value={view} onChange={setView} />}
        <Btn small led active={routing} onClick={() => studioCommand({ op: 'mode', value: !routing })}
          title="Activa el enrutado por racks de estudio">STUDIO ROUTING</Btn>
      </Row>
      {!mixer || view === 0 ? (
        <div className="rack__effects">
          <RackChain rack={rack} cfg={cfg} />
          <RackEq rack={rack} cfg={cfg} />
          {/* Empty slots take a narrow column; the slots in use share the rest. */}
          <div className="rack__slots" style={{ '--slot-cols': cfg.slots.map(s => (s.type === 0 ? 'minmax(120px, .45fr)' : 'minmax(0, 1fr)')).join(' ') } as React.CSSProperties}>
            {cfg.slots.map((s, i) => <Slot key={i} rack={rack} slot={i} s={s} />)}
          </div>
        </div>
      ) : <RackMixer rack={rack} cfg={cfg} />}
    </div>
  );
}

// v39: the SYNTH / ORGAN send-effects page is gone: those effects now load into the module's
// STUDIO RACK (core/LegacyModuleFxMigration.h), which has per-layer sends (CANAL → SLOT).

const MODULE_ROUTES = ['/piano', '/synth', '/organ'];

export default function FxView() {
  // ?rack=0..3 opens a rack directly (links from the module pages).
  const [params] = useSearchParams();
  const requested = Number(params.get('rack'));
  const [section, setSection] = useState(Number.isInteger(requested) && requested >= 0 && requested < SECTIONS.length ? requested : 3);
  const title = useMemo(() => SECTIONS[section], [section]);
  return (
    <div className="view view--fx">
      <nav className="subnav" aria-label="Secciones de efectos">
        {SECTIONS.map((s, i) => (
          <button key={s} type="button" className={`subnav__item${section === i ? ' is-active' : ''}`} aria-current={section === i} onClick={() => setSection(i)}>{s}</button>
        ))}
        <span className="subnav__title">{title}</span>
        {section < 3 && <Link className="btn btn--sm" to={`${MODULE_ROUTES[section]}?tab=fx`}>ABRIR EN {STUDIO_RACKS[section]} ↗</Link>}
      </nav>
      <RackView key={section} rack={section} />
    </div>
  );
}
