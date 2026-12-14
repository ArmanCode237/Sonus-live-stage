// EDITOR · KEYZONES · FX RACK of each module (piano, synth, organ). v39: a side bar with
// icons instead of the tab strip on top — it frees a row of height for the editor and keeps
// the module's name, the section links and its output meter in one column.
// The same components appear in the global ZONES and FX/MIX pages (overview for programs).
// v40 LIBRERÍA: a temporary section — the module's sound browser takes the central block and
// closing it (×, ESC, or after choosing) returns to the section you came from.
import { useRef, type ReactNode } from 'react';
import { OrganSoundBrowser, PianoSoundBrowser, SynthSoundBrowser } from '../../browser/ModuleBrowsers';
import { Link, useSearchParams } from 'react-router-dom';
import { api } from '../../api/client';
import { RackView } from '../fx/FxView';
import { ModuleZones } from '../zones/ZonesView';
import { useEngine } from '../../store/hooks';
import { ModuleMeter } from '../../ui/LevelMeter';

const TABS = ['editor', 'zones', 'fx', 'library'] as const;
const LABELS = ['EDITOR', 'KEYZONES', 'FX RACK', 'LIBRERÍA'];
const HINTS = ['Editar el sonido del módulo', 'Rango de teclado, octava y transposición', 'Efectos del módulo (rack con envíos por capa)',
  'Buscar y cargar sonidos sin salir del módulo (ESC vuelve)'];
const NAMES = ['PIANO', 'SYNTH', 'ORGAN'];

/** 24 px line icons: sliders (editor), keyboard (zones), rack units (fx). */
function NavIcon({ index }: { index: number }) {
  const common = { width: 24, height: 24, viewBox: '0 0 24 24', fill: 'none', stroke: 'currentColor', strokeWidth: 1.6, strokeLinecap: 'round' as const, strokeLinejoin: 'round' as const, 'aria-hidden': true };
  if (index === 0) return (
    <svg {...common}><path d="M6 3v18M12 3v18M18 3v18" /><rect x="3.5" y="13" width="5" height="3.2" rx="1" fill="currentColor" stroke="none" />
      <rect x="9.5" y="6" width="5" height="3.2" rx="1" fill="currentColor" stroke="none" /><rect x="15.5" y="10" width="5" height="3.2" rx="1" fill="currentColor" stroke="none" /></svg>);
  if (index === 1) return (
    <svg {...common}><rect x="2.5" y="5" width="19" height="14" rx="1.5" /><path d="M7.25 5v14M12 5v14M16.75 5v14" />
      <path d="M5.6 5v7.5M9.6 5v7.5M14.4 5v7.5M18.4 5v7.5" strokeWidth={2.6} /></svg>);
  if (index === 3) return (
    <svg {...common}><path d="M4 4.5h4v15H4zM10 4.5h4v15h-4z" /><path d="M16.2 5.3l3.6-.9 3 14.6-3.6.9z" transform="translate(-2.4 0)" /><path d="M5 8h2M11 8h2" /></svg>);
  return (
    <svg {...common}><rect x="3" y="3.5" width="18" height="7" rx="1.2" /><rect x="3" y="13.5" width="18" height="7" rx="1.2" />
      <circle cx="7" cy="7" r="1.2" fill="currentColor" /><circle cx="7" cy="17" r="1.2" fill="currentColor" /><path d="M11 7h6M11 17h6" /></svg>);
}

/** v39: a legacy send effect that did not fit in the rack (every slot in use) still sounds:
 *  it is listed here so it never plays unseen. */
const LEGACY = [['chorusEnabled', 'ChorusOn', 'CHORUS'], ['phaserEnabled', 'PhaserOn', 'PHASER'], ['flangerEnabled', 'FlangerOn', 'FLANGER'],
  ['tremoloEnabled', 'TremoloOn', 'TREMOLO'], ['driveEnabled', 'DriveOn', 'DRIVE'], ['autoPanEnabled', 'AutoPanOn', 'AUTO-PAN'],
  ['delayEnabled', 'DelayOn', 'DELAY'], ['reverbEnabled', 'ReverbOn', 'REVERB']] as const;
function LegacyFxNotice({ module }: { module: 1 | 2 }) {
  const prefix = module === 1 ? 'synthFx' : 'organFx';
  const fx = useEngine(s => (s?.params as Record<string, unknown> | undefined)?.[prefix]) as Record<string, unknown> | undefined;
  const on = LEGACY.filter(([key]) => fx?.[key] === true);
  if (!on.length) return null;
  return (
    <p className="legacy-fx">
      <span>Este sonido trae {on.length === 1 ? 'un efecto antiguo' : `${on.length} efectos antiguos`} ({on.map(o => o[2]).join(', ')}) que no
        {on.length === 1 ? ' cupo' : ' cupieron'} en el rack porque sus 5 slots están ocupados. Sigue sonando.</span>
      <button type="button" className="btn btn--sm" onClick={() => { for (const [, id] of on) void api.setParam(prefix + id, 0); }}>QUITARLO</button>
    </p>
  );
}

/** Signal flow of the module, so it is clear which effects belong to one layer. */
function FxFlow({ module }: { module: 1 | 2 }) {
  const synth = module === 1;
  return (
    <div className="fx-flow" aria-label="Flujo de la señal">
      <div className="fx-flow__src" title={synth ? 'Cada capa tiene sus propios INSERTS (6 efectos) y EQ: EDITOR › pestaña INSERTS' : undefined}>
        <b>{synth ? 'CAPAS A · B · C · D' : 'ÓRGANO'}</b>
        <small>{synth ? 'cada una con sus INSERTS + EQ (EDITOR › INSERTS)' : 'salida del módulo'}</small>
      </div>
      <div className="fx-flow__box is-on">
        <b>RACK DEL {NAMES[module]}</b>
        <small>{synth ? 'EQ + 5 slots de cualquier efecto · MEZCLADORA: cuánto entra cada capa a cada slot' : 'EQ + 5 slots de cualquier efecto'}</small>
      </div>
      <div className="fx-flow__out"><b>MASTER</b><small>FX / MIX</small></div>
    </div>
  );
}

function ModuleFxTab({ module }: { module: 0 | 1 | 2 }) {
  return (
    <div className="module-fx-tab">
      {module !== 0 && <FxFlow module={module} />}
      {module !== 0 && <LegacyFxNotice module={module} />}
      <RackView rack={module} />
    </div>
  );
}

export function ModuleTabs({ module, children }: { module: 0 | 1 | 2; children: ReactNode }) {
  const [params, setParams] = useSearchParams();
  const tab = Math.max(0, TABS.indexOf((params.get('tab') ?? 'editor') as (typeof TABS)[number]));
  const select = (i: number) => setParams(i === 0 ? {} : { tab: TABS[i] }, { replace: true });
  // The section LIBRERÍA returns to.
  const back = useRef(0);
  if (tab !== 3) back.current = tab;
  const closeLibrary = () => select(back.current);
  return (
    <div className="view view--module" data-section={['piano', 'synth', 'organ'][module]}>
      <nav className="module-nav" aria-label={`Secciones de ${NAMES[module]}`}>
        <span className="module-nav__name" title={`${NAMES[module]} · módulo independiente`}>{NAMES[module]}</span>
        {LABELS.map((label, i) => (
          <button key={label} type="button" className={`module-nav__item${tab === i ? ' is-active' : ''}`} aria-current={tab === i ? 'page' : undefined}
            title={HINTS[i]} onClick={() => select(i)}>
            <NavIcon index={i} /><span>{label}</span>
          </button>
        ))}
        <span className="module-nav__spacer" />
        {tab === 1 && <Link className="module-nav__link" to="/zones" title="Zonas de todos los módulos">TODAS ↗</Link>}
        {tab === 2 && <Link className="module-nav__link" to={`/fx?rack=${module}`} title="FX / MIX: todos los racks">FX / MIX ↗</Link>}
        <div className="module-nav__meter"><ModuleMeter module={module} compact /></div>
      </nav>
      <div className="module-tabs__body">
        {tab === 0 && children}
        {tab === 1 && <div className="view view--zones"><ModuleZones module={module} /></div>}
        {tab === 2 && <div className="view view--fx-module"><ModuleFxTab module={module} /></div>}
        {tab === 3 && (module === 0 ? <PianoSoundBrowser layer={0} inline onClose={closeLibrary} />
          : module === 1 ? <SynthSoundBrowser inline onClose={closeLibrary} /> : <OrganSoundBrowser inline onClose={closeLibrary} />)}
      </div>
    </div>
  );
}
