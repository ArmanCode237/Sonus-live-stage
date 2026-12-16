// Synth: factory/user browser, global controls and the four-layer voice editor.
import { useEffect, useRef, useState, type ReactNode } from 'react';
import { api } from '../../api/client';
import type { NamedPreset } from '../../api/types';
import {
  SYNTH_ENGINE_IDS, SYNTH_ENGINE_LABELS, SYNTH_TRANSIENTS, SYNTH_GLIDE_MODES, SYNTH_LAYER_COUNT, SYNTH_LAYER_NAMES, SYNTH_LFO_WAVES,
  SYNTH_OSC2_WAVES, SYNTH_UNISON_STACKS, SYNTH_VOICE_MODES, SYNTH_WAVES,
  SYNTH_WT_DISTORT, SYNTH_WT_DISTORT_HINTS, SYNTH_WT_SPECTRAL, SYNTH_WT_SPECTRAL_HINTS,
  SYNTH_WHEEL_MODES, noteName,
} from '../../data/constants';
import { SYNTH_FACTORY } from '../../data/synthFactory';
import { useEngine, useParam } from '../../store/hooks';
import { useMapAttrs } from '../../store/mappings';
import { SYNTH_ENGINE_HINTS, SYNTH_WAVE_GROUPS, oscUsage, type OscUsage } from './oscUsage';
import {
  displayName, isEdited, restoreFactoryOriginal, saveFactoryEdit, toggleFavorite, useFactoryMeta,
} from '../../store/synthFactory';
import { Modal } from '../../ui/Modal';
import { DirtyTag } from '../../ui/DirtyTag';
import { notify, runAction } from '../../store/notify';
import { setWavetables, useWavetables } from '../../store/wavetables';
import { ParamKnob } from '../../ui/Knob';
import { Btn, Field, Lcd, ParamFader, ParamLed, ParamSegmented, ParamSelect, ParamToggle, Row, Segmented } from '../../ui/controls';
import { InsertChain } from '../shared/InsertChain';
import { ModuleTabs } from '../shared/ModuleTabs';
import { SourceMeter } from '../../ui/LevelMeter';
import { useSynthPresetRef } from '../../store/synthUserPatch';
import { SynthEq } from './SynthEq';
import { Dx7Browser } from './Dx7Browser';
import { Mt32Browser } from './Mt32Browser';
import { SynthSoundBrowser } from '../../browser/ModuleBrowsers';
import { EnvGraph, GlobalPanel, ModMatrixPanel, ModSourceBar } from './ModPanel';
import { HeadVolume } from '../shared/HeadVolume';
import { formatValue } from '../../params/spec';
import { FilterScreen, LfoScreen, WaveScreen } from './SynthScreens';
import { FilterBlockDeck, FilterTypePicker, OscSlotsDeck } from './SynthV38';
import { Dx7Editor } from './Dx7Editor';
import { Mt32Editor } from './Mt32Editor';
import { SynthPresetManager } from './PresetManager';

// v41 workspace (presentation only; same parameters, hooks and actions as before):
//   patch bar      patch, browser, favourite, save, INIT and the synth VOL (0–100)
//   layer strip    A–D: power, engine, key range, level and meter · COPY / PASTE
//   GLOBAL column  macros (drag handles), synth-wide output, controller meters
//   layer editor   main area: 1 OSCILADOR (engine selector inside) · 2 FILTRO
//                  lower area: ENVOLVENTE DE FILTRO · 3 AMPLIFICADOR (+ layer output)
//                  deck: modulation sources bar + contextual tabs
//   DX7 / MT-32 bring their own voice: engine card · voice card · layer output.

/** Current value of a parameter (0 while the engine state loads). */
function useParamValue(id: string): number { return useParam(id).value ?? 0; }
const DECK_TABS = ['OSC B·C', 'FILTRO 2·ENV', 'LFO', 'MATRIZ', 'EXPRESIÓN', 'VOICE', 'SEQ', 'INSERTS'] as const;
/** Engine label by synthesis id (v38: only 0, 2, 5 and 6 exist). */
const engineLabel = (type: number) => SYNTH_ENGINE_LABELS[SYNTH_ENGINE_IDS.indexOf(type)] ?? SYNTH_ENGINE_LABELS[0];

// ---------------------------------------------------------------- browser
// The engine tracks the preset name (state.presetRefs.synth): a factory load clears it.
const loadFactory = (id: number, label: string) => runAction(() => api.loadSynthFactory(id), label, true);

/** GUARDAR: a NEW user preset (default) or the edit over the current factory slot. */
function SaveSynthDialog({ id, defaultName, edited, onClose }: { id: number; defaultName: string; edited: boolean; onClose: () => void }) {
  const [mode, setMode] = useState(0);
  const [name, setName] = useState(defaultName);
  const [userPresets, setUserPresets] = useState<NamedPreset[] | null>(null);
  useEffect(() => { api.synthPresets().then(setUserPresets).catch(() => setUserPresets([])); }, []);
  const trimmed = name.trim();
  const exists = mode === 0 && Boolean(userPresets?.some(p => p.name === trimmed));
  const save = async () => {
    if (mode === 1) { if (await saveFactoryEdit(id, trimmed)) onClose(); return; }
    const r = await runAction(() => api.saveSynthPreset(trimmed, exists), exists ? `«${trimmed}» sobrescrito` : `«${trimmed}» guardado en USUARIO`);
    if (r) onClose();
  };
  const restore = async () => { if (await restoreFactoryOriginal(id)) onClose(); };
  const slot = String(id).padStart(3, '0');
  return (
    <Modal title="GUARDAR PRESET DEL SYNTH" onClose={onClose}>
      <form className="form" onSubmit={e => { e.preventDefault(); if (trimmed) void save(); }}>
        <Segmented label="Destino" options={['NUEVO PRESET (USUARIO)', `SOBRE FÁBRICA ${slot}`]} value={mode} onChange={setMode} />
        <Field label="Nombre">
          <input className="input" autoFocus maxLength={64} value={name} onChange={e => setName(e.target.value)} aria-label="Nombre del preset" />
        </Field>
        <p className="hint">{mode === 0
          ? (exists ? `Ya existe un preset de usuario «${trimmed}»: GUARDAR lo sobrescribe.` : 'Se crea un preset nuevo en BROWSER → USUARIO. El preset de fábrica no se modifica.')
          : 'Guarda la edición sobre este preset de fábrica. El original se conserva y puede restaurarse.'}</p>
        <Row>
          {mode === 1 && edited && <Btn variant="danger" onClick={() => void restore()}>RESTAURAR ORIGINAL</Btn>}
          <span className="grow" />
          <Btn onClick={onClose}>CANCELAR</Btn>
          <Btn variant="primary" type="submit" disabled={!trimmed || (mode === 0 && userPresets === null)}>{exists ? 'SOBRESCRIBIR' : 'GUARDAR'}</Btn>
        </Row>
      </form>
    </Modal>
  );
}

/** INIT with a live-safe second click: the first click arms it for 3 s, the second runs it. */
function InitButton({ label, armedLabel, title, onRun }: { label: string; armedLabel: string; title: string; onRun: () => void }) {
  const [armed, setArmed] = useState(false);
  useEffect(() => {
    if (!armed) return;
    const t = window.setTimeout(() => setArmed(false), 3000);
    return () => window.clearTimeout(t);
  }, [armed]);
  return (
    <button type="button" className={`init-btn${armed ? ' is-armed' : ''}`} title={title} aria-label={armed ? `${armedLabel} (confirmar)` : label}
      onClick={e => { e.stopPropagation(); if (armed) { setArmed(false); onRun(); } else setArmed(true); }}>
      {armed ? armedLabel : label}
    </button>
  );
}

/** Patch bar: program display, browse, save and the synth-wide controls. */
function PatchBar({ layer }: { layer: number }) {
  const presetId = Math.round(useEngine(s => s?.params?.synthPresetId ?? 1));
  const { favorites, overrides } = useFactoryMeta();
  const [browsing, setBrowsing] = useState(false);
  const [saving, setSaving] = useState(false);
  const [managing, setManaging] = useState(false);
  const current = SYNTH_FACTORY[presetId - 1];
  const edited = isEdited(presetId, overrides);
  const total = SYNTH_FACTORY.length;
  const step = (d: number) => loadFactory(((presetId - 1 + d + total) % total) + 1, 'Synth');
  const user = useSynthPresetRef();
  const showUser = user !== null;
  return (
    <section className="patch-bar" aria-label="Patch del sintetizador">
      <ParamToggle id="synthEnabled" label="SYNTH" small />
      <Btn small onClick={() => void step(-1)} aria-label="Patch anterior">◀</Btn>
      <Lcd className="patch-lcd patch-bar__lcd">
        <div className="patch-lcd__top">{showUser
          ? <><span>{user.kind === 'USER' ? 'USER PRESET' : user.kind === 'INIT' ? 'PATCH NUEVO' : user.kind}</span><span><DirtyTag module={1} /> {user.kind === 'USER' ? 'USUARIO' : user.kind === 'INIT' ? 'SIN GUARDAR' : user.kind}</span></>
          : <><span>PATCH {String(presetId).padStart(3, '0')} / {total}</span><span><DirtyTag module={1} /> {edited ? '✎ USUARIO · ' : ''}{current?.category}</span></>}</div>
        <div className="patch-lcd__name">{showUser ? user.name : displayName(current, overrides)}</div>
      </Lcd>
      <Btn small onClick={() => void step(1)} aria-label="Patch siguiente">▶</Btn>
      <Btn small variant="browse" onClick={() => setBrowsing(true)} title="Fábrica, usuario, D-50, DX7 y MT-32">BROWSER</Btn>
      <Btn small led active={favorites.has(presetId)} onClick={() => void toggleFavorite(presetId)} title="Favorito">★</Btn>
      <Btn small variant="primary" onClick={() => setSaving(true)} title="Guardar como preset nuevo de usuario o sobre el preset de fábrica">GUARDAR</Btn>
      <Btn small onClick={() => setManaging(true)} title="Crear, editar, renombrar, duplicar y borrar tus presets del synth">PRESETS</Btn>
      <InitButton label="INIT PATCH" armedLabel="¿INIT? CONFIRMA" onRun={() => void runAction(() => api.synthInit(), 'Patch inicializado: las 4 capas, macros, modulación y efectos')}
        title="Patch nuevo desde cero: reinicia por completo las 4 capas (A con una onda SAW básica, B–D apagadas), macros, matriz, LFO, SEQ y efectos. Dos clics; no se guarda hasta GUARDAR." />
      <span className="patch-bar__spacer" />
      <HeadVolume id="synthMasterVol" />
      {browsing && <SynthSoundBrowser layer={layer} onClose={() => setBrowsing(false)} />}
      {managing && <SynthPresetManager onClose={() => setManaging(false)} />}
      {saving && <SaveSynthDialog id={presetId} defaultName={showUser && user.kind !== 'INIT' ? user.name : showUser ? 'Nuevo patch' : displayName(current, overrides)} edited={edited} onClose={() => setSaving(false)} />}
    </section>
  );
}

// ---------------------------------------------------------------- source (v37)
// The editor follows the signal: 1 · FUENTE (engine, waveform, screen) → OSCILADOR (only the
// controls this engine / waveform reads, see oscUsage.ts) → SALIDA, then 2 · FILTRO and
// 3 · AMPLIFICADOR. DX7 and MT-32 bring their own voice: no filter / envelope cards for them.

/** Waveform picker grouped by family (36 waveforms in five optgroups). */
function WavePicker({ L }: { L: string }) {
  const { value, set } = useParam(`${L}wave`);
  const mapAttrs = useMapAttrs(`${L}wave`);
  return (
    <label className="field wave-picker" {...mapAttrs}>
      <span className="field__label">FORMA DE ONDA</span>
      <select className="select" aria-label="Forma de onda" value={value === undefined ? '' : Math.round(value)} onChange={e => set(Number(e.target.value))}>
        {SYNTH_WAVE_GROUPS.map(g => (
          <optgroup key={g.name} label={g.name}>
            {g.waves.map(w => <option key={w} value={w}>{SYNTH_WAVES[w]}</option>)}
          </optgroup>
        ))}
      </select>
    </label>
  );
}

/** Wavetable picker: factory tables, the bundled Surge tables and imported tables
 *  (Vital .vitaltable or Surge/Serum-style .wt), with import. */
function WavetablePicker({ L }: { L: string }) {
  const tables = useWavetables();
  const { value, set } = useParam(`${L}wtIdx`);
  const mapAttrs = useMapAttrs(`${L}wtIdx`);
  const file = useRef<HTMLInputElement>(null);
  const [busy, setBusy] = useState(false);
  const indexed = tables.map((t, i) => [t, i] as const);
  const isImported = (src: string) => src === 'vital' || src === 'wt';
  const factory = indexed.filter(([t]) => t.source !== 'surge' && !isImported(t.source));
  const surge = indexed.filter(([t]) => t.source === 'surge');
  const imported = indexed.filter(([t]) => isImported(t.source));
  const importTable = async (f: File) => {
    setBusy(true);
    try {
      const isWt = /\.wt$/i.test(f.name);
      const r = await runAction(async () => {
        if (!isWt) return api.importVitalTable(f.name, await f.text());
        const bytes = new Uint8Array(await f.arrayBuffer());
        let hex = '';
        for (let i = 0; i < bytes.length; i++) hex += bytes[i].toString(16).padStart(2, '0');
        return api.importSurgeTable(f.name.replace(/\.wt$/i, ''), hex);
      });
      if (r?.ok) {
        setWavetables(r.tables);
        set(r.index);
        notify(`«${r.name}» importada · ${r.frames} ${r.frames === 1 ? 'fotograma' : 'fotogramas'}${r.warnings.length ? ` · ${r.warnings.join(' ')}` : ''}`, r.warnings.length ? 'info' : 'ok', r.warnings.length ? 6000 : 2600);
      }
    } finally { setBusy(false); }
  };
  return (
    <div className="wt-picker">
      <label className="field" {...mapAttrs}>
        <span className="field__label">WAVETABLE</span>
        <select className="select" aria-label="Wavetable" value={value === undefined ? '' : Math.round(value)} onChange={e => set(Number(e.target.value))}>
          <optgroup label="FÁBRICA">{factory.map(([t, i]) => <option key={i} value={i}>{t.name}</option>)}</optgroup>
          {surge.length > 0 && <optgroup label="SURGE XT">{surge.map(([t, i]) => <option key={i} value={i}>{t.name.replace(/^Surge · /, '')} · {t.frames} fr</option>)}</optgroup>}
          {imported.length > 0 && <optgroup label="IMPORTADAS">{imported.map(([t, i]) => <option key={i} value={i}>{t.name} · {t.frames} fr</option>)}</optgroup>}
        </select>
      </label>
      <Btn plain small disabled={busy} onClick={() => file.current?.click()} title="Importar una tabla de Vital (.vitaltable) o de Surge (.wt): se guarda y queda disponible en todos los programas">
        {busy ? '…' : 'IMPORTAR'}</Btn>
      <input ref={file} type="file" accept=".vitaltable,.wt" hidden onChange={e => { const f = e.target.files?.[0]; if (f) void importTable(f); e.target.value = ''; }} />
    </div>
  );
}

function SourceCard({ L, type, u }: { L: string; type: number; u: OscUsage }) {
  return (
    <fieldset className="group synth-card synth-card--source" data-stage="source"><legend><span className="stage-badge">1</span>FUENTE</legend>
      <ParamSegmented id={`${L}synthType`} label="Motor de síntesis" options={SYNTH_ENGINE_LABELS} values={SYNTH_ENGINE_IDS} />
      <p className="synth-card__hint">{SYNTH_ENGINE_HINTS[type]}</p>
      <div className="synth-card__pickers">
        {type === 0 && <WavePicker L={L} />}
        {u.wtTable && <WavetablePicker L={L} />}
      </div>
    </fieldset>
  );
}

/** A labelled cluster of knobs inside the OSCILADOR card. */
function Cluster({ title, children }: { title: string; children: ReactNode }) {
  return <div className="osc-cluster"><span className="osc-cluster__title">{title}</span><div className="knobs">{children}</div></div>;
}

/** Engine selector + the pickers this engine reads (waveform / wavetable). */
function EngineHead({ L, type, u }: { L: string; type: number; u: OscUsage }) {
  return (
    <div className="synth-osc__head">
      <ParamSegmented id={`${L}synthType`} label="Motor de síntesis" options={SYNTH_ENGINE_LABELS} values={SYNTH_ENGINE_IDS} />
      <div className="synth-osc__pickers">
        {type === 0 && <WavePicker L={L} />}
        {u.wtTable && <WavetablePicker L={L} />}
      </div>
      <p className="synth-card__hint" title={SYNTH_ENGINE_HINTS[type]}>{SYNTH_ENGINE_HINTS[type]}</p>
    </div>
  );
}

function OscCard({ L, type, wave, u }: { L: string; type: number; wave: number; u: OscUsage }) {
  const tripleVco = type === 0 && wave === 31;     // SAW = VCO 1, SUB = VCO 3 (one octave down)
  const clusters: ReactNode[] = [];
  if (u.mix.saw || u.mix.pulse || u.mix.sub || u.mix.noise) clusters.push(
    <Cluster key="mix" title="MEZCLA">
      {u.mix.saw && <ParamKnob id={`${L}saw`} label={tripleVco ? 'VCO 1' : 'SAW'} size="sm" />}
      {u.mix.pulse && <ParamKnob id={`${L}pulse`} label="PULSE" size="sm" />}
      {u.mix.sub && <ParamKnob id={`${L}sub`} label={tripleVco ? 'VCO 3' : 'SUB'} size="sm" />}
      {u.mix.noise && <ParamKnob id={`${L}noise`} label="NOISE" size="sm" />}
    </Cluster>);
  if (u.osc2Level || u.osc2Tune || u.osc2Wave) clusters.push(
    <Cluster key="osc2" title="DCO 2">
      {u.osc2Wave && <ParamSegmented id={`${L}osc2Wave`} label="Onda DCO 2" options={SYNTH_OSC2_WAVES} />}
      {u.osc2Level && <ParamKnob id={`${L}osc2`} label={u.osc2Role ?? 'LEVEL'} size="sm" />}
      {u.osc2Tune && <><ParamKnob id={`${L}osc2Semi`} label="SEMI" size="sm" /><ParamKnob id={`${L}osc2Det`} label="DETUNE" size="sm" /></>}
    </Cluster>);
  if (u.pw) clusters.push(
    <Cluster key="pw" title="PULSO"><ParamKnob id={`${L}pw`} label="PW" size="sm" />
      {u.pwm && <><ParamKnob id={`${L}pwmDepth`} label="PWM" size="sm" /><ParamKnob id={`${L}pwmRate`} label="PWM RATE" size="sm" /></>}</Cluster>);
  if (u.wtMorph) clusters.push(
    <Cluster key="wt" title="WAVETABLE">
      <ParamKnob id={`${L}wtMorph`} label={u.wtPosition ? 'POSICIÓN' : 'MORPH'} size="sm"
        title={u.wtPosition ? 'Recorre los fotogramas de la tabla (como la posición de Vital / Surge)' : 'Mezcla hacia la tabla siguiente del banco'} />
    </Cluster>);
  if (type === 2) clusters.push(<WtReadout key="wtfx" L={L} />);
  return (
    <fieldset className={`group synth-card synth-card--osc${clusters.length ? '' : ' synth-card--osc-solo'}${type === 2 ? ' synth-card--osc-wt' : ''}`} data-stage="source">
      <legend><span className="stage-badge">1</span>OSCILADOR</legend>
      <EngineHead L={L} type={type} u={u} />
      <div className="synth-osc__body">
        <WaveScreen L={L} />
        {clusters.length > 0 && <div className="osc-clusters">{clusters}</div>}
      </div>
    </fieldset>
  );
}

/** v39 WAVETABLE read-out: spectral morph (each voice rebuilds its cycle) and phase distortion.
 *  Fixed layout: the knobs stay in place (dimmed while the type is OFF) and the description
 *  has a fixed two-line slot, so choosing a type never resizes the card. */
function WtReadout({ L }: { L: string }) {
  const spec = Math.round(useParamValue(`${L}wtSpecType`));
  const dist = Math.round(useParamValue(`${L}wtDistType`));
  return (
    <>
      <div className="osc-cluster wt-fx" title={SYNTH_WT_SPECTRAL_HINTS[spec] ?? ''}>
        <span className="osc-cluster__title">MORPH ESPECTRAL</span>
        <div className="wt-fx__body">
          <ParamSelect id={`${L}wtSpecType`} label="TIPO" options={SYNTH_WT_SPECTRAL} />
          <div className={`knobs${spec > 0 ? '' : ' is-idle'}`}><ParamKnob id={`${L}wtSpecAmt`} label="AMOUNT" size="sm" /></div>
        </div>
        <p className="wt-fx__hint">{SYNTH_WT_SPECTRAL_HINTS[spec]}</p>
      </div>
      <div className="osc-cluster wt-fx" title={SYNTH_WT_DISTORT_HINTS[dist] ?? ''}>
        <span className="osc-cluster__title">DISTORSIÓN DE FASE</span>
        <div className="wt-fx__body">
          <ParamSelect id={`${L}wtDistType`} label="TIPO" options={SYNTH_WT_DISTORT} />
          <div className={`knobs${dist > 0 ? '' : ' is-idle'}`}><ParamKnob id={`${L}wtDistAmt`} label="AMOUNT" size="sm" /><ParamKnob id={`${L}wtDistPhase`} label="FASE" size="sm" /></div>
        </div>
        <p className="wt-fx__hint">{SYNTH_WT_DISTORT_HINTS[dist]}</p>
      </div>
    </>
  );
}

/** Layer output: DRIVE (into the filter), LEVEL, PAN and GAIN (trim after the inserts). */
function OutCard({ L, u }: { L: string; u: OscUsage }) {
  return (
    <fieldset className="group synth-card synth-card--out" data-stage="out"><legend>SALIDA</legend>
      <div className="knobs out-knobs">
        {u.drive && <ParamKnob id={`${L}drive`} label="DRIVE" size="sm" />}
        <ParamKnob id={`${L}vol`} label="LEVEL" size="sm" /><ParamKnob id={`${L}pan`} label="PAN" size="sm" />
        <ParamKnob id={`${L}gain`} label="GAIN" size="sm" />
      </div>
    </fieldset>
  );
}

function SourceRow({ L, layer, type, wave, u }: { L: string; layer: number; type: number; wave: number; u: OscUsage }) {
  if (!u.filter) return (
    <div className="synth-source synth-source--own">
      <SourceCard L={L} type={type} u={u} />
      {type === 5 ? <Dx7Browser layer={layer} /> : type === 6 ? <Mt32Browser layer={layer} /> : <OscCard L={L} type={type} wave={wave} u={u} />}
      <OutCard L={L} u={u} />
    </div>
  );
  return (
    <div className="synth-source synth-source--main">
      <OscCard L={L} type={type} wave={wave} u={u} />
      <FilterCard L={L} u={u} />
    </div>
  );
}

/** FILTRO 1 with DRIVE (it feeds the filter) beside its controls. */
function FilterCard({ L, u }: { L: string; u: OscUsage }) {
  return (
    <fieldset className="group filter-card" data-stage="filter"><legend><span className="stage-badge">2</span>FILTRO 1</legend>
      <FilterScreen L={L} />
      {u.filterType && <FilterTypePicker id={`${L}filtType`} />}
      <div className="knobs">
        <ParamKnob id={`${L}cut`} label="CUTOFF" /><ParamKnob id={`${L}res`} label="RESO" size="sm" />
        <ParamKnob id={`${L}hpf`} label="HPF" size="sm" /><ParamKnob id={`${L}filtKT`} label="KEY TRACK" size="sm" /><ParamKnob id={`${L}velCut`} label="VEL→CUT" size="sm" />
        {u.drive && <><span className="knobs__sep" aria-hidden="true" /><ParamKnob id={`${L}drive`} label="DRIVE" size="sm" title="Saturación a la entrada del filtro" /></>}
      </div>
    </fieldset>
  );
}

function FilterEnv({ L }: { L: string }) {
  return (
    <>
      <fieldset className="group env-card" data-stage="filter"><legend>ENVOLVENTE DE FILTRO</legend>
        <EnvGraph ids={[`${L}fAtk`, `${L}fDec`, `${L}fSus`, `${L}fRel`]} label="Envolvente de filtro" />
        <div className="knobs env-card__extra"><ParamKnob id={`${L}filtEnv`} label="AMOUNT" size="sm" /></div>
        <EnvFaders ids={[`${L}fAtk`, `${L}fDec`, `${L}fSus`, `${L}fRel`]} />
      </fieldset>
    </>
  );
}

/** A-D-S-R as vertical faders, like the slider envelopes of a hardware panel. */
function EnvFaders({ ids }: { ids: readonly string[] }) {
  return (
    <div className="env-faders" role="group" aria-label="ADSR">
      {['A', 'D', 'S', 'R'].map((label, i) => <ParamFader key={ids[i]} id={ids[i]} label={label} />)}
    </div>
  );
}

function AmpEnv({ L }: { L: string }) {
  return (
    <fieldset className="group env-card" data-stage="amp"><legend><span className="stage-badge">3</span>AMPLIFICADOR</legend>
      <EnvGraph ids={[`${L}atk`, `${L}dec`, `${L}sus`, `${L}rel`]} label="Envolvente de amplitud" />
      <div className="knobs env-card__extra"><ParamKnob id={`${L}velAmp`} label="VEL→AMP" size="sm" />
        <span className="knobs__sep" aria-hidden="true" />
        <ParamKnob id={`${L}vol`} label="LEVEL" size="sm" /><ParamKnob id={`${L}pan`} label="PAN" size="sm" />
        <ParamKnob id={`${L}gain`} label="GAIN" size="sm" />
      </div>
      <EnvFaders ids={[`${L}atk`, `${L}dec`, `${L}sus`, `${L}rel`]} />
    </fieldset>
  );
}

/** Mod wheel routes, attack transient and the remaining dynamics. */
function Expression({ L }: { L: string }) {
  return (
    <div className="deck-row">
      <fieldset className="group"><legend>MOD WHEEL</legend>
        <ParamSegmented id={`${L}wheelMode`} label="Destino de la rueda" options={SYNTH_WHEEL_MODES} />
        <div className="knobs">
          <ParamKnob id={`${L}wheelCutoff`} label="CUTOFF" size="sm" /><ParamKnob id={`${L}wheelAmp`} label="AMP" size="sm" />
          <ParamKnob id={`${L}wheelVibrato`} label="VIBRATO" size="sm" /><ParamKnob id={`${L}wheelVibRate`} label="VIB RATE" size="sm" />
          <ParamKnob id={`${L}wheelWtMorph`} label="WT MORPH" size="sm" />
        </div>
      </fieldset>
      <fieldset className="group"><legend>ATTACK TRANSIENT</legend>
        <ParamSelect id={`${L}trType`} label="TIPO" options={SYNTH_TRANSIENTS} />
        <div className="knobs">
          <ParamKnob id={`${L}trLevel`} label="LEVEL" size="sm" /><ParamKnob id={`${L}trDecay`} label="DECAY" size="sm" />
          <ParamKnob id={`${L}trBright`} label="BRIGHT" size="sm" />
        </div>
      </fieldset>
      <fieldset className="group"><legend>DYNAMICS</legend>
        <div className="knobs"><ParamKnob id={`${L}keyTrk`} label="KEY TRACK" size="sm" /><ParamKnob id={`${L}phase`} label="PHASE" size="sm" /></div>
      </fieldset>
    </div>
  );
}

function LfoLed({ n }: { n: number }) {
  const on = (useParam(`L${n}_lfoEnabled`).value ?? 0) >= .5;
  return <span className={`lfo-deck__led${on ? ' is-on' : ''}`} aria-label={on ? 'encendido' : 'apagado'} />;
}

/** LFO A-D: each belongs to its layer (direct routes) and is also a draggable mod source. */
function LfoDeck({ layer }: { layer: number }) {
  const [n, setN] = useState(layer + 1);
  const P = `L${n}_`;
  return (
    <div className="lfo-deck">
      <div className="lfo-deck__tabs" role="tablist" aria-label="LFO">
        {[1, 2, 3, 4].map(i => (
          <button key={i} type="button" role="tab" aria-selected={n === i} className={`lfo-deck__tab${n === i ? ' is-active' : ''}${i === layer + 1 ? ' is-layer' : ''}`}
            onClick={() => setN(i)} title={i === layer + 1 ? 'LFO de la capa que editas' : `LFO de la capa ${'ABCD'[i - 1]}`}>
            <LfoLed n={i} />LFO {'ABCD'[i - 1]}
          </button>
        ))}
      </div>
      <LfoScreen n={n} />
      <div className="lfo-deck__controls">
        <Row wrap><ParamToggle id={`${P}lfoEnabled`} label="ON" small /><ParamSegmented id={`${P}lfoWave`} label="Onda LFO" options={SYNTH_LFO_WAVES} />
          <ParamToggle id={`${P}lfoSync`} label="KEY SYNC" small /><ParamToggle id={`${P}lfoRandStart`} label="FASE AL AZAR" small /><ParamToggle id={`${P}lfoUnipolar`} label="UNIPOLAR" small /></Row>
        <div className="knobs">
          <ParamKnob id={`${P}lfoRate`} label="RATE" size="sm" /><ParamKnob id={`${P}lfoDepth`} label="DEPTH" size="sm" />
          <ParamKnob id={`${P}lfoDeform`} label="DEFORM" size="sm" title="Dobla la forma (SQUARE: ancho de pulso; ENV: ataque)" />
          <ParamKnob id={`${P}lfoStartPhase`} label="FASE" size="sm" title="Fase inicial con KEY SYNC" />
          <ParamKnob id={`${P}lfoDelay`} label="DELAY" size="sm" /><ParamKnob id={`${P}lfoFade`} label="FADE IN" size="sm" />
          <span className="lfo-deck__sep" aria-hidden="true" />
          <ParamKnob id={`${P}lfoPitch`} label="→PITCH" size="sm" /><ParamKnob id={`${P}lfoCutoff`} label="→CUTOFF" size="sm" />
          <ParamKnob id={`${P}lfoVolume`} label="→AMP" size="sm" /><ParamKnob id={`${P}lfoPan`} label="→PAN" size="sm" />
        </div>
        <p className="hint">LFO {'ABCD'[n - 1]} pertenece a la capa {'ABCD'[n - 1]}: sus destinos →PITCH / →CUTOFF / →AMP / →PAN actúan solo sobre esa capa.
          Arrastrando el chip «LFO {'ABCD'[n - 1]}» del riel puede modular cualquier knob de cualquier capa.</p>
      </div>
    </div>
  );
}

// The engine applies either the global voice settings (VOICE MASTER on, shared by
// layers A-D) or each layer's own; edit the set that is actually in effect.
function VoiceModeGroup({ L }: { L: string }) {
  const { value: master } = useParam('synthVoiceMaster');
  const global = (master ?? 1) >= .5;
  const id = (layerId: string, globalId: string) => (global ? globalId : `${L}${layerId}`);
  const layerName = SYNTH_LAYER_NAMES[Number(L.slice(1, 2)) - 1];
  return (
    <fieldset className="group"><legend>MODE · GLIDE · {global ? 'GLOBAL (A–D)' : `CAPA ${layerName}`}</legend>
      <ParamSegmented id="synthVoiceMaster" label="Ámbito de modo y glide" options={['POR CAPA', 'GLOBAL']} />
      <ParamSegmented id={id('voiceMode', 'synthVoiceMode')} label="Modo de voz" options={SYNTH_VOICE_MODES} />
      <Row wrap>
        <ParamToggle id={id('portamentoOn', 'synthPortamentoOn')} label="GLIDE" small />
        <ParamSegmented id={id('glideMode', 'synthGlideMode')} label="Modo glide" options={SYNTH_GLIDE_MODES} />
      </Row>
      <div className="knobs">
        <ParamKnob id={id('portamento', 'synthPortamento')} label="TIME" size="sm" /><ParamKnob id={id('slide', 'synthSlide')} label="SLIDE" size="sm" />
      </div>
    </fieldset>
  );
}

function Voice({ L }: { L: string }) {
  // v39: unison belongs to SUSTRACTIVA / WAVETABLE (inside the oscillator); DX7 and MT-32 have none.
  const type = Math.round(useParamValue(`${L}synthType`));
  const unison = type === 0 || type === 2;
  return (
    <div className="editor-grid editor-grid--3">
      <fieldset className="group"><legend>PITCH</legend>
        <div className="knobs"><ParamKnob id={`${L}oct`} label="OCTAVE" size="sm" /><ParamKnob id={`${L}semi`} label="SEMI" size="sm" /><ParamKnob id={`${L}det`} label="FINE" size="sm" /><ParamKnob id={`${L}analog`} label="ANALOG" size="sm" /></div>
      </fieldset>
      {unison && <fieldset className="group"><legend>UNISON</legend>
        <div className="knobs"><ParamKnob id={`${L}unison`} label="VOICES" size="sm" /><ParamKnob id={`${L}uniDet`} label="DETUNE" size="sm" /><ParamKnob id={`${L}uniSprd`} label="SPREAD" size="sm" /></div>
        <div className="knobs"><ParamKnob id={`${L}uniPower`} label="POWER" size="sm" /><ParamKnob id={`${L}uniBlend`} label="BLEND" size="sm" /><ParamKnob id={`${L}uniFrameSpread`} label="FRAMES" size="sm" /></div>
        <ParamSelect id={`${L}uniStack`} label="STACK" options={SYNTH_UNISON_STACKS} />
        <p className="hint">Hasta 16 copias del oscilador dentro de una sola voz: no gastan polifonía.</p>
      </fieldset>}
      <VoiceModeGroup L={L} />
    </div>
  );
}

const SEQ_DIVISIONS = ['1/4', '1/8', '1/8T', '1/16', '1/16T', '1/32'];

/** One sequencer step: playing LED, note offset, ACCENT / SLIDE (303 style) and REST. */
function SeqStep({ P, index, length, playing, readOnly }: { P: string; index: number; length: number; playing: boolean; readOnly: boolean }) {
  const note = useParam(`${P}seqStep${index}`);
  const acc = useParam(`${P}seqAcc${index}`);
  const slide = useParam(`${P}seqSlide${index}`);
  const v = Math.round(note.value ?? 99);
  const rest = v === 99;
  const accOn = (acc.value ?? 0) >= .5, slideOn = (slide.value ?? 0) >= .5;
  const off = index >= length;
  const cls = `seq-step${rest ? ' is-rest' : ''}${off ? ' is-off' : ''}${playing ? ' is-playing' : ''}${accOn ? ' is-accent' : ''}`;
  return (
    <div className={cls} aria-label={`Paso ${index + 1}`}>
      <span className="seq-step__head"><span className={`led${playing ? ' is-on' : ''}`} aria-hidden="true" />{index + 1}</span>
      <button type="button" className="icon-btn" disabled={readOnly} aria-label={`Paso ${index + 1} +1`} onClick={() => note.set(rest ? 0 : Math.min(24, v + 1))}>▲</button>
      <output className="seq-step__value">{rest ? '—' : v > 0 ? `+${v}` : v}</output>
      <button type="button" className="icon-btn" disabled={readOnly} aria-label={`Paso ${index + 1} −1`} onClick={() => note.set(rest ? 0 : Math.max(-24, v - 1))}>▼</button>
      <button type="button" className={`seq-step__flag${accOn ? ' is-on' : ''}`} disabled={readOnly} aria-pressed={accOn} title="ACCENT: paso más fuerte" onClick={() => acc.set(accOn ? 0 : 1)}>ACC</button>
      <button type="button" className={`seq-step__flag${slideOn ? ' is-on' : ''}`} disabled={readOnly} aria-pressed={slideOn} title="SLIDE: liga y desliza al paso siguiente" onClick={() => slide.set(slideOn ? 0 : 1)}>SLD</button>
      <button type="button" className="seq-step__rest" disabled={readOnly} aria-pressed={rest} onClick={() => note.set(rest ? 0 : 99)}>{rest ? 'ON' : 'REST'}</button>
    </div>
  );
}

function Seq({ L }: { L: string }) {
  const layer = Number(L.slice(1, -1)) - 1;
  const shared = (useParam('synthSeqShare').value ?? 0) >= .5;
  const clock = (useParam('synthSeqClock').value ?? 0) >= .5;
  const layerSync = (useParam(`${L}seqSync`).value ?? 0) >= .5;   // hooks never behind || / &&
  const synced = clock || layerSync;
  const P = shared ? 'L1_' : L;                              // pattern source
  const readOnly = shared && layer > 0;
  const length = Math.round(useParam(`${P}seqSteps`).value ?? 16);
  const step = useEngine(s => (s as { synthSeqStep?: number[] } | undefined)?.synthSeqStep?.[layer] ?? -1);
  return (
    <div className="seq">
      <div className="seq__transport">
        <ParamToggle id={`${L}seqOn`} label="SEQUENCER" small />
        <ParamToggle id={`${L}seqSync`} label="SYNC" small />
        <ParamSegmented id={`${L}seqDiv`} label="División" options={SEQ_DIVISIONS} />
        <div className={`seq__bpm${synced ? ' is-synced' : ''}`} title={synced ? 'Sigue el tempo master' : 'Tempo propio de la capa'}>
          <ParamKnob id={`${L}seqBpm`} label={synced ? 'BPM · MASTER' : 'BPM'} size="sm" />
        </div>
        <ParamKnob id={`${P}seqSteps`} label="STEPS" size="sm" />
        <ParamKnob id={`${P}seqGate`} label="GATE" size="sm" />
        <div className="seq__global" role="group" aria-label="Secuenciadores: global">
          <ParamToggle id="synthSeqClock" label="SYNC CLOCK" small />
          <ParamToggle id="synthSeqShare" label="SHARE PATTERN" small />
        </div>
      </div>
      <p className="hint">
        {clock ? 'SYNC CLOCK: las 4 capas siguen el tempo master y arrancan juntas. ' : ''}
        {shared ? (layer > 0 ? 'SHARE PATTERN: esta capa toca el patrón de la capa A (edítalo en A). ' : 'SHARE PATTERN: las capas B–D tocan este patrón. ') : ''}
        ACC = acento · SLD = liga y desliza al paso siguiente (estilo 303).
      </p>
      <div className={`seq__steps${readOnly ? ' is-readonly' : ''}`}>
        {Array.from({ length: 16 }, (_, i) => <SeqStep key={`${P}${i}`} P={P} index={i} length={length} playing={step === i} readOnly={readOnly} />)}
      </div>
    </div>
  );
}

/** INSERTS: this layer's own EQ and six effects (the module's shared effects are in FX RACK). */
function Inserts({ L }: { L: string }) {
  return (
    <div className="synth-inserts">
      <SynthEq L={L} />
      <InsertChain unitPrefix={u => `${L}fx${u}_`} />
    </div>
  );
}

/** Layer clipboard (COPY / PASTE between layers, or between presets). */
let layerClipboard: unknown | null = null;

function LayerTools({ layer }: { layer: number }) {
  const config = useEngine(s => s?.params?.synthLayers?.[layer]);
  const [hasClip, setHasClip] = useState(layerClipboard !== null);
  const name = SYNTH_LAYER_NAMES[layer];
  return (
    <div className="layer-tools" role="group" aria-label="Herramientas de capa">
      <Btn small onClick={() => { layerClipboard = config ? JSON.parse(JSON.stringify(config)) : null; setHasClip(layerClipboard !== null); }} title="Copia toda la capa">COPY</Btn>
      <Btn small disabled={!hasClip} onClick={() => void runAction(() => api.synthLayerApply(layer, layerClipboard), `Pegado en la capa ${name}`)} title="Pega la capa copiada">PASTE</Btn>
    </div>
  );
}

/** Layer tabs A-D: LED, engine, key range and level at a glance. */
function LayerTab({ index, active, onSelect }: { index: number; active: boolean; onSelect: () => void }) {
  const cfg = useEngine(s => s?.params?.synthLayers?.[index]) as { synthesisType?: number; keyLow?: number; keyHigh?: number; volume?: number; outGainDb?: number; dx7Voice?: string; mt32Program?: number; mt32Name?: string } | undefined;
  const gain = Math.round(cfg?.outGainDb ?? 0);
  const type = Math.round(cfg?.synthesisType ?? 0);
  // Layer volume as the 0–100 readout of its knob (same spec conversion, params/spec.ts).
  const vol = useParam(`L${index + 1}_vol`);
  const volText = vol.spec && vol.value !== undefined ? formatValue(vol.spec, vol.value) : '—';
  let engine = engineLabel(type);
  if (type === 5 && cfg?.dx7Voice && cfg.dx7Voice.length >= 310)
    engine = 'DX7 · ' + Array.from({ length: 10 }, (_, i) => String.fromCharCode(parseInt(cfg.dx7Voice!.slice((145 + i) * 2, (146 + i) * 2), 16))).join('').trim();
  if (type === 6 && cfg?.mt32Name) engine = `MT-32 · ${cfg.mt32Name}`;
  else if (type === 6) engine = `MT-32 · ${(cfg?.mt32Program ?? 0) < 64 ? 'A' : 'B'}${String(((cfg?.mt32Program ?? 0) % 64) + 1).padStart(2, '0')}`;
  return (
    <div className={`layer-tab${active ? ' is-active' : ''}`}>
      <ParamLed id={`L${index + 1}_en`} label={`Capa ${SYNTH_LAYER_NAMES[index]}`} />
      <button type="button" role="tab" aria-selected={active} className="layer-tab__main" onClick={onSelect}>
        <span className="layer-tab__letter">{SYNTH_LAYER_NAMES[index]}</span>
        <span className="layer-tab__info">
          <span className="layer-tab__engine">{engine}</span>
          {gain !== 0 && <span className="layer-tab__gain" title="GAIN de salida de la capa">{gain > 0 ? '+' : ''}{gain} dB</span>}
          <span className="layer-tab__range">{noteName(cfg?.keyLow ?? 0)}–{noteName(cfg?.keyHigh ?? 127)}</span>
          <span className="layer-tab__vol" title="LEVEL de la capa (0–100)">{volText}</span>
        </span>
        <span className="layer-tab__level" title={`LEVEL ${volText} · medidor: salida de la capa`}><SourceMeter source={5 + index} /></span>
      </button>
      <InitButton label="INIT" armedLabel="¿INIT?" onRun={() => void runAction(() => api.synthLayerApply(index, { enabled: true }, true), `Capa ${SYNTH_LAYER_NAMES[index]} inicializada`)}
        title={`INIT CAPA ${SYNTH_LAYER_NAMES[index]}: solo esta capa vuelve a una onda SAW básica (oscilador, filtro, envolventes, SEQ, inserts y EQ). Las otras capas no cambian. Dos clics.`} />
    </div>
  );
}

function SynthWorkspace({ layer, setLayer }: { layer: number; setLayer: (l: number) => void }) {
  const [deck, setDeck] = useState(0);
  const [expanded, setExpanded] = useState(false);
  const L = `L${layer + 1}_`;
  const type = Math.round(useParamValue(`${L}synthType`));
  const wave = Math.round(useParamValue(`${L}wave`));
  const tables = useWavetables();
  const tableFrames = tables[Math.round(useParamValue(`${L}wtIdx`))]?.frames ?? 1;
  const u = oscUsage(type, wave, tableFrames);
  // v42: GLOBAL column can be folded (remembered on this device; presentation only).
  // Until the user chooses, it starts folded on the narrowest canvas (960×600-class windows).
  const [globalOpen, setGlobalOpen] = useState(() => {
    let stored: string | null = null;
    try { stored = localStorage.getItem('liveStage.synth.global'); } catch { /* private mode */ }
    if (stored !== null) return stored !== '0';
    return (document.querySelector<HTMLElement>('#root > .console')?.offsetWidth ?? 1440) >= 1340;
  });
  const toggleGlobal = () => setGlobalOpen(o => { try { localStorage.setItem('liveStage.synth.global', o ? '0' : '1'); } catch { /* private mode */ } return !o; });
  return (
    <div className={`synth-workspace${globalOpen ? '' : ' is-global-folded'}`}>
      <div className="layer-tabs" role="tablist" aria-label="Capas del sintetizador">
        {Array.from({ length: SYNTH_LAYER_COUNT }, (_, i) => <LayerTab key={i} index={i} active={layer === i} onSelect={() => setLayer(i)} />)}
        <LayerTools layer={layer} />
      </div>
      <GlobalPanel open={globalOpen} onToggle={toggleGlobal} />
      <div className={`synth-editor${expanded ? ' is-deck-expanded' : ''}${u.ownVoice ? ' synth-editor--own-voice' : ''}`} data-layer={'abcd'[layer]}
        aria-label={`Capa ${SYNTH_LAYER_NAMES[layer]}`}>
        <div className="synth-editor__row synth-editor__row--engine"><SourceRow L={L} layer={layer} type={type} wave={wave} u={u} /></div>
        {u.filter && (
          <div className="synth-editor__row synth-editor__row--shape">
            <FilterEnv L={L} />
            <AmpEnv L={L} />
          </div>
        )}
        <div className="synth-deck">
          <ModSourceBar layer={layer} macros={!globalOpen} />
          <div className="tabs synth-deck__tabs" role="tablist">
            {DECK_TABS.map((t, i) => (
              <button key={t} type="button" role="tab" aria-selected={deck === i} className={`tabs__tab${deck === i ? ' is-active' : ''}`} onClick={() => setDeck(i)}>{i === 0 && type === 5 ? 'EDITOR DX7' : i === 0 && type === 6 ? 'EDITOR MT-32' : t}</button>
            ))}
            <button type="button" className={`synth-deck__expand${expanded ? ' is-on' : ''}`} aria-pressed={expanded} onClick={() => setExpanded(e => !e)}
              title={expanded ? 'Volver a mostrar FILTER y ENVELOPES' : 'Ampliar este panel sobre FILTER y ENVELOPES'}>{expanded ? '⤡ REDUCIR' : '⤢ AMPLIAR'}</button>
          </div>
          <div className="synth-deck__body" role="tabpanel" key={`${deck}-${layer}`}>
            {deck === 0 && (type === 5 ? <Dx7Editor layer={layer} /> : type === 6 ? <Mt32Editor layer={layer} /> : u.filter ? <OscSlotsDeck L={L} /> : <p className="hint deck-note">{engineLabel(type)} trae su propia voz: OSC B·C no aplica.</p>)}
            {deck === 1 && (u.filter ? <FilterBlockDeck L={L} /> : <p className="hint deck-note">{engineLabel(type)} trae su propia voz: FILTRO 2 y ENV no aplican.</p>)}
            {deck === 2 && <LfoDeck layer={layer} />}
            {deck === 3 && <ModMatrixPanel layer={layer} />}
            {deck === 4 && <Expression L={L} />}
            {deck === 5 && <Voice L={L} />}
            {deck === 6 && <Seq L={L} />}
            {deck === 7 && <Inserts L={L} />}
          </div>
        </div>
      </div>
    </div>
  );
}

export default function SynthView() {
  const [layer, setLayer] = useState(0);
  return (
    <ModuleTabs module={1}>
      <div className="view view--synth view--synth-v324">
        <PatchBar layer={layer} />
        <SynthWorkspace layer={layer} setLayer={setLayer} />
      </div>
    </ModuleTabs>
  );
}
