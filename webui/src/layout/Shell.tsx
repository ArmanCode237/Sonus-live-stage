// Sonus Live Stage Pro Console — unified navigation and control surface.
// The C++ engine remains the only source of state; this shell only presents it.
// v41 three navigation levels (same routes as before):
//   top bar     instruments PERFORM · PIANO · SYNTH · ORGAN + brand, tempo / TAP, PANIC, alerts
//   left rail   tools FX / MIX · ZONES · LIBRARY, and SETTINGS (system) at the bottom
//   status bar  engine, transport, MIDI, voices, DSP, XRUN, pedal, MAP mode, on-screen keyboard
import { useEffect, useRef, useState } from 'react';
import { NavLink, Outlet, useLocation } from 'react-router-dom';
import { Keyboard } from '../ui/Keyboard';
import { Toasts } from '../ui/Toasts';
import { useConnection, useEngine, useParam, useTransport } from '../store/hooks';
import { useUiPrefs } from '../store/uiPrefs';
import { ClockSwitch, MissingSamples, PanicButton, RecoveryChip, SessionRecovery } from './LiveAlerts';
import { useMapAttrs } from '../store/mappings';
import { MappingLayer } from '../ui/MappingLayer';
import { BrandLogo } from '../ui/BrandLogo';
import { KnobDefs } from '../ui/Knob';
import { NavIcon, type NavIconName } from '../ui/NavIcons';
import { watchDensity } from '../store/density';
import { AboutModal } from './AboutModal';

// Instruments (independent modules) first, then the tools used to build programs.
type NavEntry = { to: string; label: string; short?: string; icon: NavIconName; section?: string; title: string; description: string };
const NAV: readonly NavEntry[] = [
  { to: '/', label: 'PERFORM', icon: 'perform', section: 'perform', title: 'Performance', description: 'Todos tus instrumentos. Una sola superficie.' },
  { to: '/piano', label: 'PIANO', icon: 'piano', section: 'piano', title: 'Piano', description: 'Cinco capas, edición de muestras y performances.' },
  { to: '/synth', label: 'SYNTH', icon: 'synth', section: 'synth', title: 'Synthesizer', description: 'Cuatro capas de síntesis y control avanzado.' },
  { to: '/organ', label: 'ORGAN', icon: 'organ', section: 'organ', title: 'Organ', description: 'Drawbars, rotary y modelado de órgano.' },
  { to: '/fx', label: 'FX / MIX', short: 'FX/MIX', icon: 'fx', title: 'Effects & routing', description: 'Racks independientes, buses estéreo y envíos master.' },
  { to: '/zones', label: 'ZONES', icon: 'zones', title: 'Keyboard zones', description: 'Splits, rangos y asignaciones por capa.' },
  { to: '/library', label: 'LIBRARY', icon: 'library', title: 'Sound library', description: 'Muestras, sonidos y performances.' },
  { to: '/settings', label: 'SETTINGS', short: 'SETUP', icon: 'settings', title: 'System settings', description: 'Audio, MIDI, OSC y apariencia.' },
];
const INSTRUMENTS = NAV.slice(0, 4);
const TOOLS = NAV.slice(4, 7);
const SYSTEM = NAV[7];

const KB_PREF = 'liveStage.keyboard';

/** v52: true only after `cond` has held for `onMs`, then stays true for at least `holdMs` after it
 *  clears. Momentary DSP peaks (one slow callback) no longer make the critical bar flash in and out. */
function useSustained(cond: boolean, onMs = 2000, holdMs = 8000) {
  const since = useRef<number | null>(null);
  const until = useRef(0);
  const [on, setOn] = useState(false);
  const now = performance.now();
  if (cond) { if (since.current === null) since.current = now; if (now - since.current >= onMs) until.current = now + holdMs; }
  else since.current = null;
  const want = now < until.current;
  useEffect(() => { if (want !== on) setOn(want); }, [want, on]);
  useEffect(() => {
    if (!on) return;
    const t = window.setTimeout(() => setOn(performance.now() < until.current), Math.max(100, until.current - performance.now() + 20));
    return () => window.clearTimeout(t);
  });
  return on || want;
}

/** Bottom status bar. SETTINGS → SYSTEM can hide the monitor; critical alerts (engine offline,
 *  audio restarting, XRUN, DSP overload) always stay visible. */
function StatusBar({ keyboard, onToggleKeyboard, mapMode, onToggleMap }:
  { keyboard: boolean; onToggleKeyboard: () => void; mapMode: boolean; onToggleMap: () => void }) {
  const connection = useConnection();
  const midi = useEngine(s => s?.connectedMidiCount ?? 0);
  const voices = useEngine(s => s?.activeVoices ?? 0);
  const maxVoices = useEngine(s => s?.maxVoices ?? 0);
  const pedal = useEngine(s => s?.pedalDown ?? false);
  const underflows = useEngine(s => s?.audioUnderflows ?? 0);
  const dsp = useEngine(s => s?.dspLoad ?? 0);
  const dspPeak = useEngine(s => s?.dspPeak ?? 0);
  const maxRender = useEngine(s => s?.maxRenderMicros ?? 0);
  const recovering = useEngine(s => s?.audioRecovering ?? false);
  const transport = useTransport();
  const { statusBar } = useUiPrefs();
  const online = connection === 'online';
  // v32.4 DSP load: render time / buffer time. Amber from 70 % average, red when a peak passes 90 %.
  // v52: the engine's peak decays slowly (x0.997 per callback), so one slow callback can keep it
  // above 90 % for 1-3 s. Critical = average >= 85 % for 2 s, or the peak held >= 90 % for 5 s;
  // once shown it stays 8 s. Real dropouts still appear at once through XRUN.
  const avgBad = useSustained(dsp >= .85);
  const peakBad = useSustained(dspPeak >= .9, 5000);
  const dspWarn = useSustained(dsp >= .7);
  const dspBad = avgBad || peakBad;
  const dspClass = dspBad ? ' is-bad' : dspWarn ? ' is-warn' : '';
  const engine = (
    <span className={`statusbar__item${online ? ' is-ok' : connection === 'connecting' ? ' is-warn' : ' is-bad'}`}
      title={online ? 'Motor de audio conectado' : 'Motor desconectado: modo edición'}>
      <span className={`led${online ? ' is-on is-green' : ''}`} aria-hidden="true" />
      <span className="statusbar__key">MOTOR</span>{online ? 'ONLINE' : connection === 'connecting' ? 'CONECTANDO…' : 'DESCONECTADO'}
    </span>
  );
  const dspItem = (
    <span className={`statusbar__item${dspClass}`} title={`Carga DSP: media ${Math.round(dsp * 100)} %, pico ${Math.round(dspPeak * 100)} %, render máx. ${maxRender} µs. Por encima del 100 % hay cortes.`}>
      <span className="statusbar__key">DSP</span><b>{Math.round(dsp * 100)}</b>%
      <span className="statusbar__bar" aria-hidden="true"><span style={{ width: `${Math.min(100, Math.round(dsp * 100))}%` }} /></span>
    </span>
  );
  const xrun = (
    <span className={`statusbar__item${underflows > 0 ? ' is-warn' : ''}`} title="Interrupciones de audio (se reinician en SETTINGS)">
      <span className="statusbar__key">XRUN</span><b>{underflows}</b>
    </span>
  );
  const restarting = recovering && <span className="statusbar__item is-bad" title="La salida de audio se detuvo; el motor la está reabriendo">AUDIO REINTENTANDO…</span>;
  if (!statusBar) {
    const critical = !online || recovering || underflows > 0 || dspBad;
    return critical ? (
      <div className="statusbar statusbar--critical" role="status">
        {!online && engine}{restarting}{underflows > 0 && xrun}{dspBad && dspItem}
      </div>
    ) : null;
  }
  return (
    <div className="statusbar" role="status">
      <div className="statusbar__group">
        {engine}
        {online && <>
          <span className="statusbar__item" title={transport === 'ws' ? 'WebSocket en tiempo real' : 'Comunicación HTTP'}>
            <span className={`led${transport === 'ws' ? ' is-on is-green' : ''}`} aria-hidden="true" />
            <span className="statusbar__key">ENLACE</span>{transport === 'ws' ? 'LIVE' : 'HTTP'}
          </span>
          <span className={`statusbar__item${midi > 0 ? '' : ' is-warn'}`} title="Puertos MIDI de entrada abiertos">
            <span className={`led${midi > 0 ? ' is-on is-green' : ''}`} aria-hidden="true" /><span className="statusbar__key">MIDI</span><b>{midi}</b>
          </span>
          <span className="statusbar__item" title="Voces sonando / polifonía máxima">
            <span className="statusbar__key">VOICES</span><b>{voices}</b>/{maxVoices}
          </span>
          {dspItem}
          {xrun}
          <span className={`statusbar__item${pedal ? ' is-ok' : ''}`} title="Pedal de sustain">
            <span className={`led${pedal ? ' is-on is-green' : ''}`} aria-hidden="true" /><span className="statusbar__key">PEDAL</span>{pedal ? 'DOWN' : 'UP'}
          </span>
          {restarting}
        </>}
      </div>
      <div className="statusbar__group statusbar__group--end">
        <button type="button" className={`statusbar__toggle${mapMode ? ' is-active' : ''}`} aria-pressed={mapMode} onClick={onToggleMap}
          title="Modo MAP: resalta los controles mapeables y muestra sus mapeos MIDI / OSC (clic derecho para editar)">
          <span className={`led${mapMode ? ' is-on' : ''}`} aria-hidden="true" />MAP {mapMode ? 'ON' : 'OFF'}
        </button>
        <button type="button" className={`statusbar__toggle${keyboard ? ' is-active' : ''}`} aria-pressed={keyboard} onClick={onToggleKeyboard}
          aria-controls="stage-keyboard" title="Mostrar u ocultar el teclado de 88 teclas">
          <span className={`led${keyboard ? ' is-on' : ''}`} aria-hidden="true" />TECLADO {keyboard ? 'ON' : 'OFF'}
        </button>
      </div>
    </div>
  );
}

function Tempo() {
  const { value, set } = useParam('masterBpm');
  const mapAttrs = useMapAttrs('masterBpm');
  const taps = useRef<number[]>([]);
  const [draft, setDraft] = useState<string | null>(null);
  const [flash, setFlash] = useState(0);
  const extOn = useEngine(s => s?.midiClockSync ?? false);
  const tap = () => {
    setFlash(f => f + 1);
    const now = performance.now();
    const list = taps.current.filter(t => now - t < 2500);
    list.push(now);
    taps.current = list.slice(-6);
    if (taps.current.length > 1) {
      const gaps = taps.current.slice(1).map((t, i) => t - taps.current[i]).sort((a, b) => a - b);
      set(Math.max(30, Math.min(300, Math.round(60000 / gaps[Math.floor(gaps.length / 2)]))));
    }
  };
  const commit = () => {
    if (draft !== null) { const n = Number(draft); if (draft.trim() && Number.isFinite(n)) set(Math.min(300, Math.max(30, n))); }
    setDraft(null);
  };
  const nudge = (e: React.MouseEvent, dir: 1 | -1) => {
    if (value === undefined) return;
    set(Math.min(300, Math.max(30, Math.round(value) + dir * (e.shiftKey ? 10 : 1))));
  };
  const bpm = value === undefined ? 120 : Math.min(300, Math.max(30, value));
  return (
    // v51: tempo module of a hardware unit — [−] [LCD: TEMPO · INT/EXT, value, beat LED] [+] and
    // a column with TAP and EXT. Same parameter and actions (typed value, TAP, MIDI clock).
    <div className={`tempo${extOn ? ' is-ext' : ''}`} role="group" aria-label="Tempo global" {...mapAttrs}>
      <button type="button" className="tempo__step" onClick={e => nudge(e, -1)} aria-label="Bajar el tempo 1 BPM"
        title="−1 BPM (Shift: −10)" disabled={extOn}>−</button>
      <label className="tempo__lcd" title="Tempo global: escribe el valor y pulsa Enter">
        <span className="tempo__head">
          <span key={flash} className={`tempo__beat${flash ? ' is-flash' : ''}`} aria-hidden="true"
            style={{ '--beat': `${(60 / bpm).toFixed(3)}s` } as React.CSSProperties} />
          <span className="tempo__label">TEMPO</span>
          <span className="tempo__src">{extOn ? 'EXT' : 'INT'}</span>
        </span>
        <span className="tempo__readout">
          <input className="tempo__input" inputMode="numeric" aria-label="Tempo en BPM"
            value={draft ?? (value === undefined ? '' : String(Math.round(value)))}
            onChange={e => setDraft(e.target.value)} onBlur={commit}
            onKeyDown={e => { if (e.key === 'Enter') (e.target as HTMLInputElement).blur(); if (e.key === 'Escape') setDraft(null); }} />
          <span className="tempo__unit">BPM</span>
        </span>
      </label>
      <button type="button" className="tempo__step" onClick={e => nudge(e, 1)} aria-label="Subir el tempo 1 BPM"
        title="+1 BPM (Shift: +10)" disabled={extOn}>+</button>
      <span className="tempo__keys">
        <button type="button" className="tempo__btn tempo__tap" onClick={tap} title="Pulsa al ritmo (2 o más toques) para fijar el tempo">TAP</button>
        <ClockSwitch />
      </span>
    </div>
  );
}

const MAP_PREF = 'liveStage.mapMode';
/** MAP: outlines every mappable control and shows each mapping's source. */
function useMapMode(): [boolean, () => void] {
  const [on, setOn] = useState<boolean>(() => { try { return localStorage.getItem(MAP_PREF) === '1'; } catch { return false; } });
  useEffect(() => {
    document.documentElement.classList.toggle('map-mode', on);
    try { localStorage.setItem(MAP_PREF, on ? '1' : '0'); } catch { /* private mode */ }
  }, [on]);
  return [on, () => setOn(v => !v)];
}

export function Shell() {
  const { pathname } = useLocation();
  const connection = useConnection();
  const current = NAV.find(n => n.to === pathname) ?? NAV[0];
  const [keyboard, setKeyboard] = useState<boolean>(() => {
    try { const stored = localStorage.getItem(KB_PREF); return stored === null ? false : stored === '1'; }
    catch { return false; }
  });
  useEffect(() => { document.documentElement.classList.toggle('has-keyboard', keyboard); }, [keyboard]);
  useEffect(() => { document.title = `${current.title} · Sonus Live Stage`; }, [current.title]);
  const toggleKeyboard = () => setKeyboard(v => {
    try { localStorage.setItem(KB_PREF, v ? '0' : '1'); } catch { /* private mode */ }
    return !v;
  });
  const online = connection === 'online';
  const [about, setAbout] = useState(false);
  const [mapMode, toggleMap] = useMapMode();
  const consoleRef = useRef<HTMLDivElement>(null);
  useEffect(() => (consoleRef.current ? watchDensity(consoleRef.current) : undefined), []);
  const link = (n: NavEntry, cls: string) => (
    <NavLink key={n.to} to={n.to} end={n.to === '/'} title={`${n.title} — ${n.description}`} aria-label={n.label}
      data-section={n.section} className={({ isActive }) => `${cls}${isActive ? ' is-active' : ''}`}>
      <span className={`${cls}-icon`}><NavIcon name={n.icon} /></span><span className={`${cls}-text`}>{n.short ?? n.label}</span>
    </NavLink>
  );
  return (
    <div className="console" ref={consoleRef}>
      <KnobDefs />
      <header className="console__head">
        <button type="button" className="brand" onClick={() => setAbout(true)} aria-label="Sonus Live Stage — acerca de"
          title="Acerca de Sonus Live Stage">
          <BrandLogo size={34} className="brand__mark" />
          <span className="brand__copy">
            <strong>SONUS <span>LIVE STAGE</span></strong>
            <small className="crumb" title={online ? 'Motor conectado' : 'Motor desconectado: modo edición'}>
              <span className={`led${online ? ' is-on is-green' : ''}`} aria-hidden="true" />{current.label}
            </small>
          </span>
        </button>
        <h1 className="sr-only">{current.title}</h1>
        <nav className="instnav" aria-label="Instrumentos">
          {INSTRUMENTS.map(n => link(n, 'instnav__link'))}
        </nav>
        <div className="console__head-spacer" />
        <MissingSamples />
        <RecoveryChip />
        <Tempo />
        <PanicButton />
      </header>
      <nav className="rail" aria-label="Herramientas y sistema">
        <div className="rail__group" role="group" aria-label="Herramientas">{TOOLS.map(n => link(n, 'rail__link'))}</div>
        <div className="rail__group rail__group--system" role="group" aria-label="Sistema">{link(SYSTEM, 'rail__link')}</div>
      </nav>
      <main className="console__main" id="main-content"><Outlet /></main>
      {keyboard && <footer className="console__keys" id="stage-keyboard"><Keyboard /></footer>}
      <StatusBar keyboard={keyboard} onToggleKeyboard={toggleKeyboard} mapMode={mapMode} onToggleMap={toggleMap} />
      <Toasts />
      <SessionRecovery />
      <MappingLayer />
      {about && <AboutModal onClose={() => setAbout(false)} />}
    </div>
  );
}
