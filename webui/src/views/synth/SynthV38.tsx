// v38 voice editor panels (Surge-inspired architecture, see docs/ANALISIS-SURGE.md):
// OSC B / OSC C with selectable models + the mixer, FILTER 2 with routing, the
// waveshaper and the envelope engine (ANALOG / DIGITAL with stage shapes).
import {
  SYNTH_ENV_MODES, SYNTH_ENV_SHAPES, SYNTH_FILTER_GROUPS, SYNTH_FILTER_ROUTINGS, SYNTH_FILTER_TYPES,
  SYNTH_OSC_MODEL_PARAMS, SYNTH_OSC_MODELS, SYNTH_SHAPERS,
} from '../../data/constants';
import { useParam } from '../../store/hooks';
import { useMapAttrs } from '../../store/mappings';
import { useWavetables } from '../../store/wavetables';
import { ParamKnob } from '../../ui/Knob';
import { ParamSegmented, ParamSelect, ParamToggle, Row } from '../../ui/controls';

const MODEL_HINTS: readonly string[] = [
  'Apagado: elige un modelo para sumarlo a OSC A.',
  'Pulso → saw → doble saw (SHAPE), ancho de pulso o separación (WIDTH) y sub-octava.',
  'Senoidal con 8 formas, feedback de fase y plegado (FOLD).',
  'Tabla de onda propia: POSICIÓN recorre los fotogramas, FORMANT (a la derecha del centro) comprime el ciclo, SATURA la calienta.',
  'FM de 2 operadores: RATIO de la moduladora (0.25–12), INDEX y FEEDBACK.',
  'Cuerda física (Karplus-Strong): DECAY, TONE del lazo y EXCITER continuo (arco / soplo).',
  'Ruido S&H afinado: CORREL (−1 áspero … +1 suave) y TONE.',
  'Siete sierras desafinadas (supersaw): DETUNE y MIX de las laterales.',
];

/** Value of a parameter (0 while the engine state loads). */
function useValue(id: string): number { return useParam(id).value ?? 0; }

/** Grouped filter type select (15 models in three families). */
export function FilterTypePicker({ id, label = 'TIPO' }: { id: string; label?: string }) {
  const { value, set } = useParam(id);
  const mapAttrs = useMapAttrs(id);
  return (
    <label className="field filter-picker" {...mapAttrs}>
      <span className="field__label">{label}</span>
      <select className="select" aria-label={label} value={value === undefined ? '' : Math.round(value)} onChange={e => set(Number(e.target.value))}>
        {SYNTH_FILTER_GROUPS.map(g => (
          <optgroup key={g.name} label={g.name}>
            {g.types.map(t => <option key={t} value={t}>{SYNTH_FILTER_TYPES[t]}</option>)}
          </optgroup>
        ))}
      </select>
    </label>
  );
}

function SlotTablePicker({ id }: { id: string }) {
  const tables = useWavetables();
  const { value, set } = useParam(id);
  const mapAttrs = useMapAttrs(id);
  return (
    <label className="field" {...mapAttrs}>
      <span className="field__label">TABLA</span>
      <select className="select" aria-label="Tabla de OSC" value={value === undefined ? '' : Math.round(value)} onChange={e => set(Number(e.target.value))}>
        {tables.map((t, i) => <option key={i} value={i}>{t.name}{t.frames > 1 ? ` · ${t.frames} fr` : ''}</option>)}
      </select>
    </label>
  );
}

function OscSlot({ L, s }: { L: string; s: 'B' | 'C' }) {
  const P = `${L}osc${s}`;
  const model = Math.round(useValue(`${P}Model`));
  const names = SYNTH_OSC_MODEL_PARAMS[model] ?? ['', '', ''];
  const syncable = model > 0 && model !== 5 && model !== 6;
  return (
    <fieldset className={`group osc-slot${model ? '' : ' is-off'}`} data-stage="source"><legend>OSC {s}</legend>
      <Row wrap>
        <ParamSelect id={`${P}Model`} label="MODELO" options={SYNTH_OSC_MODELS} />
        {model === 3 && <SlotTablePicker id={`${P}Table`} />}
        {syncable && <ParamToggle id={`${P}Sync`} label="SYNC A" small />}
      </Row>
      {model > 0 && (
        <div className="knobs">
          <ParamKnob id={`${P}Level`} label="LEVEL" size="sm" />
          <ParamKnob id={`${P}Oct`} label="OCT" size="sm" /><ParamKnob id={`${P}Semi`} label="SEMI" size="sm" />
          <ParamKnob id={`${P}Fine`} label="FINE" size="sm" />
          {names.map((n, i) => n ? <ParamKnob key={n} id={`${P}P${i + 1}`} label={n} size="sm" /> : null)}
        </div>
      )}
      <p className="hint osc-slot__hint">{MODEL_HINTS[model] ?? ''}</p>
    </fieldset>
  );
}

/** Deck: MEZCLA (OSC A level, ring A×B, FM C→B) + OSC B + OSC C. */
export function OscSlotsDeck({ L }: { L: string }) {
  const b = Math.round(useValue(`${L}oscBModel`)), c = Math.round(useValue(`${L}oscCModel`));
  return (
    <div className="deck-row osc-slots">
      <fieldset className="group osc-mixer" data-stage="source"><legend>MEZCLA</legend>
        <div className="knobs">
          <ParamKnob id={`${L}oscALevel`} label="OSC A" size="sm" />
          <ParamKnob id={`${L}ringAB`} label="RING A×B" size="sm" title={b ? 'Modulación en anillo de OSC A por OSC B' : 'Activa OSC B para usar el ring'} />
          <ParamKnob id={`${L}fmCB`} label="FM C→B" size="sm" title={b && c ? 'OSC C modula la fase de OSC B' : 'Requiere OSC B y OSC C encendidos'} />
        </div>
      </fieldset>
      <OscSlot L={L} s="B" />
      <OscSlot L={L} s="C" />
    </div>
  );
}

export function EnvEngine({ L, prefix, title }: { L: string; prefix: 'amp' | 'filt'; title: string }) {
  const digital = Math.round(useValue(`${L}${prefix}EnvMode`)) === 1;
  return (
    <fieldset className="group env-engine" data-stage={prefix === 'amp' ? 'amp' : 'filter'}><legend>{title}</legend>
      <ParamSegmented id={`${L}${prefix}EnvMode`} label={`Modo ${title}`} options={SYNTH_ENV_MODES} />
      {digital
        ? <Row wrap>
            <ParamSelect id={`${L}${prefix}AtkShape`} label="ATAQUE" options={SYNTH_ENV_SHAPES} />
            <ParamSelect id={`${L}${prefix}DecShape`} label="DECAY" options={SYNTH_ENV_SHAPES} />
            <ParamSelect id={`${L}${prefix}RelShape`} label="RELEASE" options={SYNTH_ENV_SHAPES} />
          </Row>
        : <p className="hint">ANALOG: curvas RC (como el ADSR analógico de Surge). DIGITAL: tiempos exactos y forma por etapa.</p>}
    </fieldset>
  );
}

/** v44 SYNTH RACK: FILTRO 2 + WAVESHAPER (v45: the filter envelope is inside FILTRO 1, the amp one on AMP · EXPRESIÓN). */
export function Filter2Deck({ L }: { L: string }) {
  return <div className="deck-row filter-block"><Filter2AndShaper L={L} /></div>;
}

/** Deck: FILTRO 2 (type, routing, cutoff…), WAVESHAPER and the envelope engines. */
export function FilterBlockDeck({ L }: { L: string }) {
  return (
    <div className="deck-row filter-block">
      <Filter2AndShaper L={L} />
      <EnvEngine L={L} prefix="amp" title="ENV AMP" />
      <EnvEngine L={L} prefix="filt" title="ENV FILTRO" />
    </div>
  );
}

function Filter2AndShaper({ L }: { L: string }) {
  const on = useValue(`${L}filter2On`) >= .5;
  const shaper = Math.round(useValue(`${L}shaperType`));
  return (
    <>
      <fieldset className={`group filter2${on ? '' : ' is-off'}`} data-stage="filter"><legend>FILTRO 2</legend>
        <Row wrap>
          <ParamToggle id={`${L}filter2On`} label="ON" small />
          <FilterTypePicker id={`${L}filter2Type`} />
          <ParamSegmented id={`${L}filterRouting`} label="Ruta de filtros" options={SYNTH_FILTER_ROUTINGS} />
        </Row>
        <div className="knobs">
          <ParamKnob id={`${L}cutoff2Hz`} label="CUTOFF" size="sm" /><ParamKnob id={`${L}resonance2Q`} label="RESO" size="sm" />
          <ParamKnob id={`${L}filter2EnvAmt`} label="ENV AMT" size="sm" /><ParamKnob id={`${L}filter2KeyTrack`} label="KEY TRACK" size="sm" />
        </div>
        <p className="hint">SERIE: FILTRO 1 → SHAPER → FILTRO 2 · PARALELO: (F1 + F2) → SHAPER. Comparte la envolvente de filtro.</p>
      </fieldset>
      <fieldset className={`group shaper${shaper ? '' : ' is-off'}`} data-stage="filter"><legend>WAVESHAPER</legend>
        <ParamSelect id={`${L}shaperType`} label="TIPO" options={SYNTH_SHAPERS} />
        <div className="knobs"><ParamKnob id={`${L}shaperDrive`} label="DRIVE" size="sm" /></div>
      </fieldset>
    </>
  );
}
