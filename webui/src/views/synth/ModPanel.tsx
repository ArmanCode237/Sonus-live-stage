// v32.3 modulation UI: draggable source chips, the per-layer matrix, macro knobs and
// envelope graphs. Hold a chip and drop it on any knob of the layer (it glows while you
// drag); the coloured ring on the knob shows the modulation range (knob -> knob + amount).
import { useMemo, useState } from 'react';
import { useEngine, useParam } from '../../store/hooks';
import {
  MOD_CURVES, MOD_DRAG_TYPE, MOD_MAX, MOD_SOURCES, MOD_TARGETS, connectMod, modSource, modTarget, modTargetLabel,
  saveModConnections, setModDragging, useModConnections, type ModConnection,
} from '../../store/modMatrix';
import { ParamKnob } from '../../ui/Knob';
import { Btn, Empty, Select } from '../../ui/controls';

function RailChip({ id, sub, short, mine }: { id: number; sub?: string; short?: string; mine?: boolean }) {
  const s = modSource(id);
  return (
    <span className={`mod-chip mod-rail__chip${s.voice ? ' mod-chip--voice' : ''}${mine ? ' is-mine' : ''}`} draggable style={{ ['--chip' as string]: s.color }}
      title={`${s.name}${sub ? ` (${sub})` : ''}: arrástralo a un knob${s.voice ? ' (por voz: filtro, osciladores, mezcla, envolventes, nivel, pan, pitch)' : ''}`}
      onDragStart={e => { e.dataTransfer.setData(MOD_DRAG_TYPE, String(s.id)); e.dataTransfer.effectAllowed = 'link'; setModDragging(s.id); }}
      onDragEnd={() => setModDragging(null)}>
      <span className="mod-chip__dot" aria-hidden="true" /><span className="mod-rail__name">{short ?? s.name}</span>
      {sub && <span className="mod-rail__sub">{sub}</span>}
    </span>
  );
}

function LiveMeter({ label, value, bipolar }: { label: string; value: number; bipolar?: boolean }) {
  const v = Math.max(bipolar ? -1 : 0, Math.min(1, value));
  const style = bipolar
    ? { left: `${50 + Math.min(0, v) * 50}%`, width: `${Math.abs(v) * 50}%` }
    : { left: '0%', width: `${v * 100}%` };
  return (
    <div className="mod-rail__meter" aria-label={`${label} ${Math.round(v * 100)} %`}>
      <span>{label}</span><span className={`mod-rail__bar${bipolar ? ' is-bipolar' : ''}`}><span style={style} /></span>
    </div>
  );
}

/** v41 GLOBAL column (affects layers A–D): macros with their drag handles, the synth-wide
 *  output controls (formerly in the patch bar) and the live bend / wheel meters. */
export function GlobalPanel({ open = true, onToggle }: { open?: boolean; onToggle?: () => void }) {
  const bend = useEngine(s => (s as { pitchBend?: number } | null)?.pitchBend ?? 0);
  const wheel = useEngine(s => (s as { modWheel?: number } | null)?.modWheel ?? 0);
  // v42: folded to a thin strip, the editor gets the width (macros move to the MOD bar).
  if (!open) return (
    <aside className="mod-rail syn-global is-folded" aria-label="Controles globales del synth (plegados)">
      <button type="button" className="syn-global__unfold" aria-expanded={false} onClick={onToggle} title="Mostrar GLOBAL: macros y salida del synth (capas A–D)">
        <span aria-hidden="true">▸</span><span className="syn-global__vlabel">GLOBAL</span>
      </button>
    </aside>
  );
  return (
    <aside className="mod-rail syn-global" aria-label="Controles globales del synth (capas A–D)">
      <div className="syn-global__head"><span>GLOBAL<small>CAPAS A–D</small></span>
        {onToggle && <button type="button" className="syn-global__fold" aria-expanded onClick={onToggle} title="Plegar GLOBAL para dar más ancho al editor">◂</button>}</div>
      <div className="studio-global__macros"><div className="mod-rail__title">MACROS</div>
      <div className="mod-rail__macros">
        {[1, 2, 3, 4].map(m => (
          <div key={m} className="mod-rail__macro">
            <ParamKnob id={`synthMacro${m}`} label={`MACRO ${m}`} size="sm" />
            <RailChip id={11 + m} short={`⠿ M${m}`} />
          </div>
        ))}
      </div>
      </div>
      <div className="studio-global__output"><div className="mod-rail__title">SALIDA</div>
      <div className="syn-global__knobs">
        <ParamKnob id="synthOutGainDb" label="GAIN" size="sm" /><ParamKnob id="synthMacroCutoff" label="BRIGHT" size="sm" />
        <ParamKnob id="synthPan" label="PAN" size="sm" /><ParamKnob id="synthTune" label="TUNE" size="sm" />
        <ParamKnob id="synthWheelGlobalCutoff" label="WHL CUT" size="sm" /><ParamKnob id="synthWheelGlobalAmpDb" label="WHL AMP" size="sm" />
      </div>
      </div>
      <div className="mod-rail__live">
        <LiveMeter label="PB" value={bend > 1.5 ? (bend - 8192) / 8192 : bend} bipolar />
        <LiveMeter label="MW" value={wheel > 1.5 ? wheel / 127 : wheel} />
      </div>
    </aside>
  );
}

/** v47 GLOBAL in the SYNTH side column (it acts on layers A–D, so it stays in view whatever the
 *  page or layer): MACRO 1–4, the synth output and the live pitch-bend / mod-wheel meters.
 *  The macros are dragged onto knobs from their M1–M4 chips under MODULACIÓN. */
export function SideGlobal() {
  const bend = useEngine(s => (s as { pitchBend?: number } | null)?.pitchBend ?? 0);
  const wheel = useEngine(s => (s as { modWheel?: number } | null)?.modWheel ?? 0);
  return (
    <div className="srk-global" role="group" aria-label="GLOBAL: macros y salida del synth (capas A–D)">
      <div className="srk-side__title" title="Afecta a las cuatro capas A–D">GLOBAL · A–D</div>
      <div className="srk-global__knobs">
        {[1, 2, 3, 4].map(m => <ParamKnob key={m} id={`synthMacro${m}`} label={`MAC ${m}`} size="sm" title={`MACRO ${m}: arrastra el chip M${m} (MODULACIÓN) a un knob para asignarla`} />)}
        <ParamKnob id="synthOutGainDb" label="GAIN" size="sm" /><ParamKnob id="synthMacroCutoff" label="BRIGHT" size="sm" />
        <ParamKnob id="synthPan" label="PAN" size="sm" /><ParamKnob id="synthTune" label="TUNE" size="sm" />
        <ParamKnob id="synthWheelGlobalCutoff" label="WHL CUT" size="sm" /><ParamKnob id="synthWheelGlobalAmpDb" label="WHL AMP" size="sm" />
        <div className="srk-global__live">
          <LiveMeter label="PB" value={bend > 1.5 ? (bend - 8192) / 8192 : bend} bipolar />
          <LiveMeter label="MW" value={wheel > 1.5 ? wheel / 127 : wheel} />
        </div>
      </div>
    </div>
  );
}

/** v41 modulation sources as one bar above the deck (Vital-style): drag a chip onto any knob
 *  of the layer. Same chips, same drag data and colours as the former vertical rail. */
export function ModSourceBar({ layer, macros = false }: { layer: number; macros?: boolean }) {
  return (
    <div className="mod-bar" role="group" aria-label={`Fuentes de modulación: arrastra a un knob de la capa ${'ABCD'[layer]}`}>
      <span className="mod-bar__title" title={`Arrastra una fuente a un knob de la capa ${'ABCD'[layer]}`}>MOD ⠿</span>
      <div className="mod-bar__group" aria-label="LFO">
        {[7, 8, 9, 10].map(id => <RailChip key={id} id={id} mine={id - 7 === layer} sub={id - 7 === layer ? 'esta capa' : undefined} />)}
      </div>
      <div className="mod-bar__group" aria-label="Control">{[0, 1, 2, 11].map(id => <RailChip key={id} id={id} short={modSource(id).name === 'AFTERTOUCH' ? 'AFTER' : undefined} />)}</div>
      <div className="mod-bar__group" aria-label="Por voz">
        {[3, 4, 5, 6].map(id => <RailChip key={id} id={id} />)}
        <RailChip id={16} sub={`LFO ${'ABCD'[layer]}`} />
        <RailChip id={17} />
      </div>
      {macros && <div className="mod-bar__group" aria-label="Macros">{[1, 2, 3, 4].map(m => <RailChip key={m} id={11 + m} short={`M${m}`} />)}</div>}
    </div>
  );
}

function LfoAutoOn({ source, layer }: { source: number; layer: number }) {
  // An LFO used as a source must run: show its switch next to the row. VOICE LFO is the layer's own LFO.
  const lfo = source >= 7 && source <= 10 ? source - 6 : source === 16 ? layer + 1 : 0;
  const { value, set } = useParam(lfo ? `L${lfo}_lfoEnabled` : '__none__');
  if (!lfo || (value ?? 0) >= .5) return null;
  return <Btn small onClick={() => set(1)} title="Este LFO está apagado: no modula hasta encenderlo">ENCENDER LFO {'ABCD'[lfo - 1]}</Btn>;
}

/** Connections of one layer (amount, polarity, curve, remove) + a keyboard way to add one. */
export function ModMatrixPanel({ layer }: { layer: number }) {
  const all = useModConnections();
  const rows = useMemo(() => all.map((c, i) => ({ c, i })).filter(({ c }) => modTarget(c.target)?.layer === layer), [all, layer]);
  const [source, setSource] = useState(0);
  const [suffix, setSuffix] = useState('cut');
  const update = (index: number, patch: Partial<ModConnection>) =>
    void saveModConnections(all.map((c, i) => (i === index ? { ...c, ...patch } : c)), 'Modulación actualizada');
  const remove = (index: number) => void saveModConnections(all.filter((_, i) => i !== index), 'Conexión eliminada');
  return (
    <fieldset className="group group--wide mod-matrix"><legend>MOD MATRIX · CAPA {'ABCD'[layer]} ({all.length}/{MOD_MAX})</legend>
      {rows.length === 0 && <Empty>Sin conexiones: arrastra una fuente del riel MOD a cualquier knob.</Empty>}
      {rows.map(({ c, i }) => {
        const src = modSource(c.source);
        return (
          <div key={i} className="mod-row" style={{ ['--chip' as string]: src.color }}>
            <span className="mod-row__source"><span className="mod-chip__dot" aria-hidden="true" />{src.name}</span>
            <span className="mod-row__arrow" aria-hidden="true">→</span>
            <span className="mod-row__target">{modTargetLabel(c.target)}</span>
            <label className="mod-row__amount">
              <input type="range" min={-100} max={100} step={1} value={Math.round(c.amount * 100)} aria-label="Cantidad"
                onChange={e => update(i, { amount: Number(e.target.value) / 100 })} />
              <output>{c.amount > 0 ? '+' : ''}{Math.round(c.amount * 100)}%</output>
            </label>
            <button type="button" className={`mod-row__flag${c.bipolar ? ' is-on' : ''}`} aria-pressed={c.bipolar}
              title="BIPOLAR: oscila alrededor del knob (± cantidad)" onClick={() => update(i, { bipolar: !c.bipolar })}>±</button>
            <Select label="Curva" value={c.curve} options={MOD_CURVES.map((n, k) => ({ value: k, label: n }))} onChange={v => update(i, { curve: Number(v) })} />
            <LfoAutoOn source={c.source} layer={layer} />
            <button type="button" className="icon-btn" aria-label="Quitar conexión" onClick={() => remove(i)}>×</button>
          </div>
        );
      })}
      <div className="mod-row mod-row--add">
        <Select label="Fuente" value={source} options={MOD_SOURCES.map(s => ({ value: s.id, label: s.name }))} onChange={v => setSource(Number(v))} />
        <span className="mod-row__arrow" aria-hidden="true">→</span>
        <Select label="Destino" value={suffix} options={Object.entries(MOD_TARGETS).map(([k, n]) => ({ value: k, label: n }))} onChange={setSuffix} />
        <Btn small variant="primary" onClick={() => void connectMod(all, source, `L${layer + 1}_${suffix}`)}>CONECTAR</Btn>
        <span className="hint">Desde = valor del knob · hasta = knob + cantidad. ± oscila a ambos lados.</span>
      </div>
    </fieldset>
  );
}

/** Four macro knobs: modulation sources that MIDI learn can also drive. */
export function MacroKnobs() {
  return (
    <div className="knobs macro-knobs" aria-label="Macros">
      {[1, 2, 3, 4].map(m => <ParamKnob key={m} id={`synthMacro${m}`} label={`MACRO ${m}`} size="sm" />)}
    </div>
  );
}

/** ADSR curve of a layer envelope (seconds on a compressed time axis). */
export function EnvGraph({ ids, label }: { ids: [string, string, string, string]; label: string }) {
  const a = useParam(ids[0]).value ?? .01, d = useParam(ids[1]).value ?? .3, s = useParam(ids[2]).value ?? .7, r = useParam(ids[3]).value ?? .3;
  const t = (x: number) => Math.sqrt(Math.max(0, x));            // compress long times
  const hold = .35, total = t(a) + t(d) + hold + t(r);
  const w = 160, h = 48, px = (x: number) => (x / total) * (w - 8) + 4, py = (y: number) => h - 4 - y * (h - 10);
  const x1 = px(t(a)), x2 = px(t(a) + t(d)), x3 = px(t(a) + t(d) + hold), x4 = px(total);
  const path = `M${px(0)} ${py(0)}L${x1} ${py(1)}L${x2} ${py(s)}L${x3} ${py(s)}L${x4} ${py(0)}`;
  return (
    <svg className="env-graph" viewBox={`0 0 ${w} ${h}`} preserveAspectRatio="none" role="img" aria-label={`${label}: A ${a.toFixed(2)} s, D ${d.toFixed(2)} s, S ${(s * 100).toFixed(0)} %, R ${r.toFixed(2)} s`}>
      {/* v41: discreet grid (quarters of level, stage boundaries) and round nodes drawn as
          zero-length round-capped strokes, so they stay circular in the stretched graph. */}
      {[.25, .5, .75].map(y => <line key={y} className="env-graph__grid" x1={4} x2={w - 4} y1={py(y)} y2={py(y)} />)}
      <path className="env-graph__fill" d={`${path}Z`} />
      <path className="env-graph__line" d={path} />
      {[x1, x2, x3].map((x, i) => <line key={i} className="env-graph__mark" x1={x} x2={x} y1={4} y2={h - 4} />)}
      {[[x1, py(1)], [x2, py(s)], [x3, py(s)]].map(([x, y], i) => <path key={`n${i}`} className="env-graph__node" d={`M${x} ${y}h.01`} />)}
    </svg>
  );
}
