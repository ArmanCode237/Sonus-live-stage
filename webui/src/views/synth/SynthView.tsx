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
import { FitText } from '../../ui/FitText';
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
import { SynthSoundBrowser } from '../../browser/ModuleBrowsers';
import { EnvGraph, ModMatrixPanel, ModSourceBar, SideGlobal } from './ModPanel';
import { HeadVolume } from '../shared/HeadVolume';
import { formatValue } from '../../params/spec';
import { FilterScreen, LfoScreen, WaveScreen } from './SynthScreens';
import { EnvEngine, Filter2Deck, FilterTypePicker, OscSlotsDeck } from './SynthV38';
import { Dx7Editor } from './Dx7Editor';
import { Mt32Editor } from './Mt32Editor';
import { D50Editor } from './D50Editor';
import { D50List } from './D50Library';
import { SynthPresetManager } from './PresetManager';

// Studio workspace: independent full-canvas pages, persistent layer/context controls.
// Audio actions, parameter IDs, mapping, hooks and engine-specific conditions are retained.

/** Current value of a parameter (0 while the engine state loads). */
function useParamValue(id: string): number { return useParam(id).value ?? 0; }
// v44 SYNTH RACK: one screen per page, no page scroll. v47: three working pages for our own
// engines (SUSTRACTIVA / WAVETABLE), following the signal: FUENTE · FILTROS · AMP (three
// columns), EXPRESIÓN · MOD · SEQ (what moves the sound) and INSERTS / EQ. DX7 / MT-32 / D-50
// bring their own voice: VOZ, EDITOR, EXPRESIÓN · MOD · SEQ and INSERTS / EQ. GLOBAL (A–D)
// lives in the side column with the layers.
const DECK_TABS = [
  { key: 'src', title: 'FUENTE · FILTROS · AMP', hint: 'Osciladores A–C, filtros 1 y 2, waveshaper y amplificador', icon: 'osc' },
  { key: 'edit', title: 'EDITOR', hint: 'Editor completo de la voz del motor', icon: 'filter' },
  { key: 'mod', title: 'EXPRESIÓN · MOD · SEQ', hint: 'Rueda, transiente, dinámica, modo y glide, LFO A–D, matriz y secuenciador', icon: 'lfo' },
  { key: 'fx', title: 'INSERTS / EQ', hint: 'Procesamiento propio de la capa', icon: 'fx' },
] as const;
type DeckKey = typeof DECK_TABS[number]['key'];
/** Page keys saved by v44–v46 -> the v47 page that holds them now ('filter' was the DX7 / MT-32 / D-50 editor too). */
const LEGACY_PAGES: Record<string, DeckKey> = {
  filter: 'src', amp: 'src', env: 'src', voice: 'src', global: 'src', expr: 'mod', lfo: 'mod', matrix: 'mod', seq: 'mod',
};

/** Small line icons only; no simulated telemetry. */
function WorkspaceIcon({ name }: { name: 'osc' | 'filter' | 'env' | 'lfo' | 'matrix' | 'expression' | 'voice' | 'seq' | 'fx' | 'global' }) {
  const paths = {
    osc: 'M2 15 7 5v10l5-10v10l6-10', filter: 'M2 6h7q4 0 5 4l4 7', env: 'M2 17 6 4l4 7h5l3 6',
    lfo: 'M2 10q4-12 8 0t8 0', matrix: 'M4 3v14M10 3v14M16 3v14M3 6h14M3 14h14',
    expression: 'M3 16 8 9l4 3 5-8', voice: 'M3 4v12M7 6v8M11 3v14M15 7v6M19 5v10',
    seq: 'M3 15V9h3v6zM9 15V5h3v10zM15 15v-8h3v8z', fx: 'M3 5h14v10H3zM6 9h2m4 2h2',
    global: 'M10 2.5a7.5 7.5 0 1 0 .01 0M2.5 10h15M10 2.5q-4 7.5 0 15q4-7.5 0-15',
  };
  return <svg className="studio-tab__icon" viewBox="0 0 20 20" width="20" height="20" fill="none" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true"><path d={paths[name]} /></svg>;
}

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
    <section className="patch-bar srk-patch" aria-label="Patch del sintetizador">
      <div className="srk-patch__id">
      <ParamToggle id="synthEnabled" label="SYNTH" small />
      <Btn small onClick={() => void step(-1)} aria-label="Patch anterior">◀</Btn>
      <Lcd className="patch-lcd patch-bar__lcd">
        <div className="patch-lcd__top">{showUser
          ? <><span>{user.kind === 'USER' ? 'USER PRESET' : user.kind === 'INIT' ? 'PATCH NUEVO' : user.kind}</span><span><DirtyTag module={1} /> {user.kind === 'USER' ? 'USUARIO' : user.kind === 'INIT' ? 'SIN GUARDAR' : user.kind}</span></>
          : <><span>PATCH {String(presetId).padStart(3, '0')} / {total}</span><span><DirtyTag module={1} /> {edited ? '✎ USUARIO · ' : ''}{current?.category}</span></>}</div>
        <div className="patch-lcd__name"><FitText text={showUser ? user.name : displayName(current, overrides)} /></div>
      </Lcd>
      <Btn small onClick={() => void step(1)} aria-label="Patch siguiente">▶</Btn>
      </div>
      <div className="srk-patch__actions">
      <Btn small variant="browse" onClick={() => setBrowsing(true)} title="Patches de fábrica y de usuario (las voces DX7, los timbres MT-32 y los patches D-50 están en FUENTE de su capa)">BROWSER</Btn>
      <Btn small led active={favorites.has(presetId)} onClick={() => void toggleFavorite(presetId)} title="Favorito">★</Btn>
      <Btn small variant="primary" onClick={() => setSaving(true)} title="Guardar como preset nuevo de usuario o sobre el preset de fábrica">GUARDAR</Btn>
      <Btn small onClick={() => setManaging(true)} title="Crear, editar, renombrar, duplicar y borrar tus presets del synth">PRESETS</Btn>
      <InitButton label="INIT PATCH" armedLabel="¿INIT? CONFIRMA" onRun={() => void runAction(() => api.synthInit(), 'Patch inicializado: las 4 capas, macros, modulación y efectos')}
        title="Patch nuevo desde cero: reinicia por completo las 4 capas (A con una onda SAW básica, B–D apagadas), macros, matriz, LFO, SEQ y efectos. Dos clics; no se guarda hasta GUARDAR." />
      </div>
      <div className="srk-patch__out"><HeadVolume id="synthMasterVol" /></div>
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

function SourceCard({ L, type, u, d50 }: { L: string; type: number; u: OscUsage; d50?: boolean }) {
  return (
    <fieldset className="group synth-card synth-card--source" data-stage="source"><legend><span className="stage-badge">1</span>FUENTE</legend>
      <ParamSegmented id={`${L}synthType`} label="Motor de síntesis" options={SYNTH_ENGINE_LABELS} values={SYNTH_ENGINE_IDS} />
      <p className="synth-card__hint">{type === 6 && !d50
        ? 'Timbre MT-32 de un patch antiguo (Munt). Elige un patch D-50 o INIT para usar el motor D-50.'
        : SYNTH_ENGINE_HINTS[type]}</p>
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

function OscBody({ L, type, wave, u }: { L: string; type: number; wave: number; u: OscUsage }) {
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
  // v45: tuning and unison live with the oscillator (they were the VOICE page).
  clusters.push(
    <Cluster key="pitch" title="AFINACIÓN">
      <ParamKnob id={`${L}oct`} label="OCTAVE" size="sm" /><ParamKnob id={`${L}semi`} label="SEMI" size="sm" />
      <ParamKnob id={`${L}det`} label="FINE" size="sm" /><ParamKnob id={`${L}analog`} label="ANALOG" size="sm" />
    </Cluster>);
  return (
    <div className={`synth-osc__body${type === 2 ? ' synth-osc__body--wt' : ''}`}>
      <WaveScreen L={L} />
      {clusters.length > 0 && <div className="osc-clusters">{clusters}</div>}
    </div>
  );
}

/** v39 unison inside the oscillator (SUSTRACTIVA / WAVETABLE): up to 16 copies of OSC A. */
function UnisonCluster({ L }: { L: string }) {
  return (
    <div className="osc-cluster osc-cluster--unison" title="Hasta 16 copias del oscilador dentro de una sola voz: no gastan polifonía">
      <span className="osc-cluster__title">UNISON</span>
      <div className="knobs">
        <ParamKnob id={`${L}unison`} label="VOICES" size="sm" /><ParamKnob id={`${L}uniDet`} label="DETUNE" size="sm" />
        <ParamKnob id={`${L}uniSprd`} label="SPREAD" size="sm" /><ParamKnob id={`${L}uniPower`} label="POWER" size="sm" />
        <ParamKnob id={`${L}uniBlend`} label="BLEND" size="sm" /><ParamKnob id={`${L}uniFrameSpread`} label="FRAMES" size="sm" />
      </div>
      <ParamSelect id={`${L}uniStack`} label="STACK" options={SYNTH_UNISON_STACKS} />
    </div>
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

/** v48 D-50 layer source: the D-50 cartridges, INIT, save and install (one D-50 engine, also for
 *  creating). A layer from an old patch that still holds an MT-32 timbre (Munt) says so: it keeps
 *  playing it until a D-50 patch or INIT replaces it. */
function LaSource({ layer, d50 }: { layer: number; d50: boolean }) {
  return (
    <div className="la-src">
      {!d50 && <p className="hint la-src__legacy">Esta capa conserva un timbre MT-32 de un patch antiguo (Munt; sin ROMs del MT-32 no suena). Carga un patch D-50 o pulsa INIT para pasarla al motor D-50.</p>}
      <fieldset className="group synth-card voice-card d50-src" data-stage="source"><legend>D-50 · PATCH</legend><D50List layer={layer} /></fieldset>
    </div>
  );
}

/** Tuning of an own-voice layer (DX7 / D-50). */
function PitchCard({ L }: { L: string }) {
  return (
    <fieldset className="group synth-card synth-card--pitch" data-stage="source"><legend>AFINACIÓN</legend>
      <div className="knobs"><ParamKnob id={`${L}oct`} label="OCTAVE" size="sm" /><ParamKnob id={`${L}semi`} label="SEMI" size="sm" />
        <ParamKnob id={`${L}det`} label="FINE" size="sm" /><ParamKnob id={`${L}analog`} label="ANALOG" size="sm" /></div>
    </fieldset>
  );
}

function SourceRow({ L, layer, type, wave, u, d50 }: { L: string; layer: number; type: number; wave: number; u: OscUsage; d50?: boolean }) {
  // v48 FM · DX7: one page, the voice row on top and the whole operator editor below.
  if (type === 5) return (
    <div className="dx7-page">
      <div className="dx7-page__voice">
        <SourceCard L={L} type={type} u={u} />
        <PitchCard L={L} />
        <Dx7Browser layer={layer} />
        <OutCard L={L} u={u} />
      </div>
      <Dx7Editor key={layer} layer={layer} />
    </div>
  );
  if (!u.filter) return (
    <div className={`synth-source synth-source--own${type === 6 ? ' synth-source--d50' : ''}`}>
      <div className="synth-source__col">
        <SourceCard L={L} type={type} u={u} d50={d50} />
        <PitchCard L={L} />
      </div>
      <LaSource layer={layer} d50={!!d50} />
      <OutCard L={L} u={u} />
    </div>
  );
  return <SoundPage L={L} type={type} wave={wave} u={u} />;
}

// ---------------------------------------------------------------- v47 FUENTE · FILTROS · AMP
/** Remembered tab of a page column (per column, not per layer). */
function useColTab<K extends string>(name: string, keys: readonly K[]): [K, (k: K) => void] {
  const [tab, setTab] = useState<K>(() => {
    try { const k = localStorage.getItem(`liveStage.synth.col.${name}`) as K | null; return k && keys.includes(k) ? k : keys[0]; } catch { return keys[0]; }
  });
  return [tab, (k: K) => { setTab(k); try { localStorage.setItem(`liveStage.synth.col.${name}`, k); } catch { /* private mode */ } }];
}

/** Column of the signal path: numbered title, its own small tabs and a body that fills the height. */
function SignalColumn<K extends string>({ n, title, stage, tabs, tab, onTab, head, children }: {
  n: number; title: string; stage: 'source' | 'filter' | 'amp';
  tabs?: readonly { key: K; label: string; on?: boolean }[]; tab?: K; onTab?: (k: K) => void; head?: ReactNode; children: ReactNode;
}) {
  return (
    <section className={`srk-col srk-col--${stage}`} data-stage={stage} aria-label={title}>
      <header className="srk-col__head">
        <span className="srk-col__title"><span className="stage-badge">{n}</span>{title}</span>
        {tabs && (
          <div className="srk-col__tabs" role="tablist" aria-label={`${title}: secciones`}>
            {tabs.map(t => (
              <button key={t.key} type="button" role="tab" aria-selected={tab === t.key} className={`srk-col__tab${tab === t.key ? ' is-active' : ''}`}
                onClick={() => onTab?.(t.key)}>
                {t.on !== undefined && <span className={`srk-col__led${t.on ? ' is-on' : ''}`} aria-hidden="true" />}{t.label}
              </button>
            ))}
          </div>
        )}
      </header>
      {head}
      <div className="srk-col__body">{children}</div>
    </section>
  );
}

const SRC_TABS = ['a', 'bc', 'uni'] as const;
const FILTER_TABS = ['f1', 'f2'] as const;

function SoundPage({ L, type, wave, u }: { L: string; type: number; wave: number; u: OscUsage }) {
  const [src, setSrc] = useColTab('src', SRC_TABS);
  const [flt, setFlt] = useColTab('filter', FILTER_TABS);
  // Every hook runs on every render (never inside || / &&: React error #310 when the first side flips).
  const oscB = useParamValue(`${L}oscBModel`), oscC = useParamValue(`${L}oscCModel`);
  const unison = useParamValue(`${L}unison`);
  const filter2 = useParamValue(`${L}filter2On`), shaper = useParamValue(`${L}shaperType`);
  const bc = Math.round(oscB) > 0 || Math.round(oscC) > 0;
  const uni = Math.round(unison) > 1;
  const f2 = filter2 >= .5 || Math.round(shaper) > 0;
  return (
    <div className="srk-sound">
      <SignalColumn n={1} title="FUENTE" stage="source" tab={src} onTab={setSrc}
        tabs={[{ key: 'a', label: 'OSC A' }, { key: 'bc', label: 'OSC B · C', on: bc }, { key: 'uni', label: 'UNISON', on: uni }]}
        head={<EngineHead L={L} type={type} u={u} />}>
        {src === 'a' && <OscBody L={L} type={type} wave={wave} u={u} />}
        {src === 'bc' && <OscSlotsDeck L={L} />}
        {src === 'uni' && <UnisonCluster L={L} />}
      </SignalColumn>
      <SignalColumn n={2} title="FILTROS" stage="filter" tab={flt} onTab={setFlt}
        tabs={[{ key: 'f1', label: 'FILTRO 1' }, { key: 'f2', label: 'FILTRO 2 · SHAPER', on: f2 }]}>
        {flt === 'f1' ? <Filter1Body L={L} u={u} /> : <Filter2Deck L={L} />}
      </SignalColumn>
      <SignalColumn n={3} title="AMPLIFICADOR" stage="amp">
        <AmpBody L={L} />
      </SignalColumn>
    </div>
  );
}

/** FILTRO 1 with DRIVE (it feeds the filter) beside its controls. */
function Filter1Body({ L, u }: { L: string; u: OscUsage }) {
  return (
    <div className="filter-card">
      <FilterScreen L={L} />
      {u.filterType && <FilterTypePicker id={`${L}filtType`} />}
      <div className="knobs">
        <ParamKnob id={`${L}cut`} label="CUTOFF" /><ParamKnob id={`${L}res`} label="RESO" size="sm" />
        <ParamKnob id={`${L}hpf`} label="HPF" size="sm" /><ParamKnob id={`${L}filtKT`} label="KEY TRACK" size="sm" /><ParamKnob id={`${L}velCut`} label="VEL→CUT" size="sm" />
        {u.drive && <><span className="knobs__sep" aria-hidden="true" /><ParamKnob id={`${L}drive`} label="DRIVE" size="sm" title="Saturación a la entrada del filtro" /></>}
      </div>
      <FilterEnvPane L={L} />
    </div>
  );
}

/** Envelope card: graph on top, then [A D S R faders | extra knobs] in one row. */
/** v45: the filter envelope inside FILTRO 1 (graph, ADSR, amount and its engine). */
function FilterEnvPane({ L }: { L: string }) {
  const ids = [`${L}fAtk`, `${L}fDec`, `${L}fSus`, `${L}fRel`] as [string, string, string, string];
  return (
    <div className="filter-env" role="group" aria-label="Envolvente de filtro">
      <span className="osc-cluster__title">ENVOLVENTE DE FILTRO</span>
      <EnvGraph ids={ids} label="Envolvente de filtro" />
      <div className="srk-env__ctl">
        <EnvFaders ids={ids} />
        <div className="knobs env-card__extra"><ParamKnob id={`${L}filtEnv`} label="AMOUNT" size="sm" /></div>
      </div>
      <EnvEngine L={L} prefix="filt" title="MOTOR" />
    </div>
  );
}

function EnvFaders({ ids }: { ids: readonly string[] }) {
  return (
    <div className="env-faders" role="group" aria-label="ADSR">
      {['A', 'D', 'S', 'R'].map((label, i) => <ParamFader key={ids[i]} id={ids[i]} label={label} />)}
    </div>
  );
}

function AmpBody({ L }: { L: string }) {
  const ids = [`${L}atk`, `${L}dec`, `${L}sus`, `${L}rel`] as [string, string, string, string];
  return (
    <div className="env-card amp-body">
      <EnvGraph ids={ids} label="Envolvente de amplitud" />
      <div className="srk-env__ctl">
        <EnvFaders ids={ids} />
        <div className="knobs env-card__extra"><ParamKnob id={`${L}velAmp`} label="VEL→AMP" size="sm" />
          <ParamKnob id={`${L}vol`} label="LEVEL" size="sm" /><ParamKnob id={`${L}pan`} label="PAN" size="sm" />
          <ParamKnob id={`${L}gain`} label="GAIN" size="sm" />
        </div>
      </div>
      <EnvEngine L={L} prefix="amp" title="MOTOR · ENV AMP" />
    </div>
  );
}

/** Mod wheel routes, attack transient and the remaining dynamics. */
function Expression({ L, stacked, children }: { L: string; stacked?: boolean; children?: ReactNode }) {
  return (
    <div className={stacked ? 'srk-expr' : 'deck-row'}>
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
      {children}
    </div>
  );
}

function LfoLed({ n }: { n: number }) {
  const on = (useParam(`L${n}_lfoEnabled`).value ?? 0) >= .5;
  return <span className={`lfo-deck__led${on ? ' is-on' : ''}`} aria-label={on ? 'encendido' : 'apagado'} />;
}

/** LFO A-D: each belongs to its layer (direct routes) and is also a draggable mod source. */
function LfoDeck({ layer, children }: { layer: number; children?: ReactNode }) {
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
      {children && <div className="lfo-deck__matrix">{children}</div>}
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
  const cfg = useEngine(s => s?.params?.synthLayers?.[index]) as { synthesisType?: number; keyLow?: number; keyHigh?: number; volume?: number; outGainDb?: number; dx7Voice?: string; mt32Program?: number; mt32Name?: string; d50Name?: string } | undefined;
  const gain = Math.round(cfg?.outGainDb ?? 0);
  const type = Math.round(cfg?.synthesisType ?? 0);
  // Layer volume as the 0–100 readout of its knob (same spec conversion, params/spec.ts).
  const vol = useParam(`L${index + 1}_vol`);
  const volText = vol.spec && vol.value !== undefined ? formatValue(vol.spec, vol.value) : '—';
  let engine = engineLabel(type);
  if (type === 5 && cfg?.dx7Voice && cfg.dx7Voice.length >= 310)
    engine = 'DX7 · ' + Array.from({ length: 10 }, (_, i) => String.fromCharCode(parseInt(cfg.dx7Voice!.slice((145 + i) * 2, (146 + i) * 2), 16))).join('').trim();
  if (type === 6 && cfg?.d50Name) engine = `D-50 · ${cfg.d50Name}`;
  else if (type === 6 && cfg?.mt32Name) engine = `MT-32 · ${cfg.mt32Name}`;   // old patch: MT-32 timbre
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
  const [deck, setDeck] = useState<DeckKey>(() => {
    try {
      const k = localStorage.getItem('liveStage.synth.page') ?? '';
      return (DECK_TABS.some(t => t.key === k) ? k : LEGACY_PAGES[k] ?? 'src') as DeckKey;
    } catch { return 'src'; }
  });
  const pageRef = useRef<HTMLDivElement>(null);
  useEffect(() => { if (pageRef.current) pageRef.current.scrollTop = 0; }, [deck]);
  const L = `L${layer + 1}_`;
  const type = Math.round(useParamValue(`${L}synthType`));
  const wave = Math.round(useParamValue(`${L}wave`));
  const tables = useWavetables();
  const tableFrames = tables[Math.round(useParamValue(`${L}wtIdx`))]?.frames ?? 1;
  const u = oscUsage(type, wave, tableFrames);
  // v45: a native D-50 patch on the LA · MT-32 engine has its own editor.
  const d50 = useEngine(s => !!(s?.params?.synthLayers?.[layer] as { d50Patch?: string } | undefined)?.d50Patch) && type === 6;
  // DX7 / MT-32 / D-50 bring their own voice: FILTROS becomes their editor, and the expression,
  // mode and glide join their FUENTE page (no amp envelope of ours: theirs is in the voice).
  // v48: the DX7 operators live on its first page; the D-50 keeps D-50 EDIT.
  const tabs = DECK_TABS.filter(t => t.key !== 'edit' || (u.ownVoice && type !== 5));
  const page: DeckKey = tabs.some(t => t.key === deck) ? deck : 'src';   // EDITOR only exists for DX7 / MT-32 / D-50
  const choose = (k: DeckKey) => { setDeck(k); try { localStorage.setItem('liveStage.synth.page', k); } catch { /* private mode */ } };
  const tabTitle = (k: DeckKey, title: string) =>
    k === 'src' && type === 5 ? 'DX7 · VOZ Y OPERADORES' : k === 'src' && type === 6 ? 'D-50 / PATCH'
      : k === 'edit' && d50 ? 'D-50 EDIT' : k === 'edit' && type === 6 ? 'PARCIALES · MT-32' : title;
  const ownEditor = d50 ? <D50Editor key={layer} layer={layer} /> : type === 6 ? <Mt32Editor key={layer} layer={layer} />
    : <p className="hint deck-note">{engineLabel(type)} trae su propia voz: se edita en {tabTitle('src', 'FUENTE')}.</p>;
  return (
    <div className="synth-workspace srk-body">
      <aside className="srk-side" aria-label="Capas y fuentes de modulación">
        <div className="srk-side__title">CAPAS</div>
        <div className="layer-tabs srk-layers" role="tablist" aria-label="Capas del sintetizador">
          {Array.from({ length: SYNTH_LAYER_COUNT }, (_, i) => <LayerTab key={i} index={i} active={layer === i} onSelect={() => setLayer(i)} />)}
        </div>
        <LayerTools layer={layer} />
        <SideGlobal />
        <div className="srk-side__title">MODULACIÓN</div>
        <ModSourceBar layer={layer} macros />
      </aside>
      <div className={`synth-editor srk-main${u.ownVoice ? ' synth-editor--own-voice' : ''}`} data-layer={'abcd'[layer]} aria-label={`Capa ${SYNTH_LAYER_NAMES[layer]}`}>
        <div className="srk-nav">
          <div className="srk-tabs" role="tablist" aria-label={`Páginas del synth · capa ${SYNTH_LAYER_NAMES[layer]}`}>
            {tabs.map(t => (
              <button key={t.key} type="button" role="tab" aria-selected={page === t.key} aria-controls={page === t.key ? 'srk-page' : undefined}
                id={`srk-tab-${t.key}`} className={`srk-tab${page === t.key ? ' is-active' : ''}`}
                onClick={() => choose(t.key)} title={t.hint}>
                <WorkspaceIcon name={t.icon} /><span>{tabTitle(t.key, t.title)}</span>
              </button>
            ))}
          </div>
          <span className="srk-context" title="Capa en edición y su motor">
            CAPA <b>{SYNTH_LAYER_NAMES[layer]}</b> · {d50 ? 'D-50' : engineLabel(type)}
          </span>
        </div>
        <div id="srk-page" ref={pageRef} className={`srk-page srk-page--${page}`} role="tabpanel" aria-labelledby={`srk-tab-${page}`} key={`${page}-${layer}`}>
          {page === 'src' && <SourceRow L={L} layer={layer} type={type} wave={wave} u={u} d50={d50} />}
          {page === 'edit' && ownEditor}
          {page === 'mod' && (
            <div className="srk-motion">
              <div className="srk-motion__lfo"><LfoDeck layer={layer} /></div>
              <div className="srk-motion__matrix"><ModMatrixPanel layer={layer} /></div>
              <div className="srk-motion__expr"><Expression L={L} stacked /></div>
              <div className="srk-motion__voice"><VoiceModeGroup L={L} /></div>
              <div className="srk-motion__seq"><Seq L={L} /></div>
            </div>
          )}
          {page === 'fx' && <Inserts L={L} />}
        </div>
      </div>
    </div>
  );
}

export default function SynthView() {
  const [layer, setLayer] = useState(0);
  return (
    <ModuleTabs module={1}>
      <div className="view view--synth view--synth-v324 view--synth-rack">
        <PatchBar layer={layer} />
        <SynthWorkspace layer={layer} setLayer={setLayer} />
      </div>
    </ModuleTabs>
  );
}
