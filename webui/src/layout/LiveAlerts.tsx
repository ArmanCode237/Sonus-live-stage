// v32.4 live-safety alerts: session recovery after an unexpected exit, samples missing
// from the 8 programs (checked at startup), PANIC and the MIDI CLOCK follow switch.
import { useState, useSyncExternalStore } from 'react';
import { api } from '../api/client';
import { useEngine } from '../store/hooks';
import { useMapAttrs } from '../store/mappings';
import { notify, runAction } from '../store/notify';
import { panic, usePanicPhase } from '../store/panic';
import { Modal } from '../ui/Modal';
import { Btn, Row } from '../ui/controls';

// v40: «later» hides the dialog for this session only; the file stays on disk, the header chip
// (RecoveryChip) reopens it, and the engine offers it again on every start until it is
// restored or explicitly discarded. Closing the dialog (× / Esc) never deletes anything.
let recoveryLater = false;
const recoveryListeners = new Set<() => void>();
const setRecoveryLater = (later: boolean) => { recoveryLater = later; recoveryListeners.forEach(l => l()); };
const useRecoveryLater = () => useSyncExternalStore(cb => { recoveryListeners.add(cb); return () => { recoveryListeners.delete(cb); }; }, () => recoveryLater);

/** Offered after a crash / power loss: restore the autosaved edit buffer, discard it, or decide later. */
export function SessionRecovery() {
  const info = useEngine(s => s?.sessionRecovery ?? null);
  const later = useRecoveryLater();
  const [busy, setBusy] = useState(false);
  const [confirmDiscard, setConfirmDiscard] = useState(false);
  if (!info || later) return null;
  const postpone = () => { setConfirmDiscard(false); setRecoveryLater(true); };
  // The dialog only closes when the engine confirms (runAction returns undefined on error).
  const discard = async () => {
    setBusy(true);
    const r = await runAction(() => api.sessionDiscard(), 'Autoguardado descartado');
    setBusy(false);
    if (!r?.ok) setConfirmDiscard(false);
  };
  const restore = async () => {
    setBusy(true);
    const r = await runAction(() => api.sessionRestore(), 'Sesión restaurada', true);
    setBusy(false);
    if (r?.warning) notify(r.warning, 'error');
  };
  return (
    <Modal title="RECUPERAR SESIÓN" onClose={postpone}>
      <div className="form">
        <p>La sesión anterior terminó de forma inesperada. Hay un autoguardado de la edición en curso
          {info.programName ? <> («<b>{info.programName}</b>»)</> : null}{info.savedAt ? <> del <b>{info.savedAt}</b></> : null}.</p>
        <p className="hint">RESTAURAR recupera el buffer de edición (sonidos, capas, efectos y mapeos) sin tocar los programas guardados.
          MÁS TARDE lo conserva: el aviso <b>RECUPERAR</b> de la cabecera lo vuelve a abrir, y se ofrecerá en cada arranque hasta que decidas.</p>
        {confirmDiscard ? (
          <Row>
            <span className="grow hint hint--warn">¿Borrar el autoguardado? No se puede deshacer.</span>
            <Btn onClick={() => setConfirmDiscard(false)} disabled={busy}>CANCELAR</Btn>
            <Btn variant="danger" onClick={() => void discard()} disabled={busy}>BORRAR</Btn>
          </Row>
        ) : (
          <Row>
            <Btn onClick={() => setConfirmDiscard(true)} disabled={busy}>DESCARTAR…</Btn>
            <span className="grow" />
            <Btn onClick={postpone} disabled={busy}>MÁS TARDE</Btn>
            <Btn variant="primary" onClick={() => void restore()} disabled={busy}>RESTAURAR</Btn>
          </Row>
        )}
      </div>
    </Modal>
  );
}

/** Header chip while a recovery is pending and the dialog was postponed. */
export function RecoveryChip() {
  const info = useEngine(s => s?.sessionRecovery ?? null);
  const later = useRecoveryLater();
  if (!info || !later) return null;
  return (
    <button type="button" className="head-alert head-alert--recovery" onClick={() => setRecoveryLater(false)}
      title={`Hay una sesión sin restaurar${info.savedAt ? ` (${info.savedAt})` : ''}: clic para restaurarla o descartarla`}>
      <span className="led is-on" aria-hidden="true" /><span className="head-alert__text">RECUPERAR</span>
    </button>
  );
}

const NO_MISSING: { slot: number; program: string; file: string }[] = [];

/** Header chip when a program references samples that are not on disk. */
export function MissingSamples() {
  const missing = useEngine(s => s?.missingSamples ?? NO_MISSING);   // stable fallback (no render loop)
  const [open, setOpen] = useState(false);
  if (!missing.length) return null;
  return (
    <>
      <button type="button" className="head-alert" onClick={() => setOpen(true)}
        title={`${missing.length} sample${missing.length > 1 ? 's' : ''} de los programas no se encuentra${missing.length > 1 ? 'n' : ''} en disco: clic para ver cuáles`}
        aria-label={`${missing.length} samples no encontrados`}>
        <span className="led is-on" aria-hidden="true" /><b className="head-alert__count">{missing.length}</b>
        <span className="head-alert__text">SAMPLE{missing.length > 1 ? 'S' : ''} <span className="head-alert__long">NO ENCONTRADO{missing.length > 1 ? 'S' : ''}</span><span className="head-alert__short">FALTA{missing.length > 1 ? 'N' : ''}</span></span>
      </button>
      {open && (
        <Modal title="SAMPLES NO ENCONTRADOS" onClose={() => setOpen(false)}>
          <p className="hint">Estos programas usan archivos que no se encontraron ni en su ruta guardada ni en las carpetas registradas en
            LIBRARY: esas capas sonarán vacías. Añade la carpeta que los contiene en LIBRARY (se buscan por nombre de archivo) o vuelve a
            cargar el sample antes de la presentación.</p>
          <ul className="list">{missing.map((m, i) => (
            <li key={i} className="list__row"><span className="list__main">PROGRAM {String(m.slot).padStart(2, '0')} · {m.program || '—'}</span>
              <code>{m.file}</code></li>))}</ul>
        </Modal>
      )}
    </>
  );
}

/** PANIC: every note off (with fades), sustain released, bend / wheel centred. Mappable (MAP). */
export function PanicButton() {
  const mapAttrs = useMapAttrs('panic');
  // v40: emergency path (store/panic.ts), never queued behind loads / saves.
  const phase = usePanicPhase();
  return (
    <button type="button" className={`head-panic is-${phase}`} {...mapAttrs} onClick={() => void panic()} data-phase={phase}
      title="PANIC: apaga todas las notas (con fundido), suelta el pedal y centra bend y rueda. Mapeable a un pad o pedal en modo MAP.">
      PANIC
    </button>
  );
}

/** EXT: follow an external MIDI Clock (tempo + START restarts the synth sequencers). */
export function ClockSwitch() {
  const on = useEngine(s => s?.midiClockSync ?? false);
  const active = useEngine(s => s?.midiClockActive ?? false);
  const bpm = useEngine(s => s?.midiClockBpm ?? 0);
  return (
    <button type="button" className={`tempo__btn tempo__ext${on ? ' is-on' : ''}${active ? ' is-receiving' : ''}`} aria-pressed={on}
      onClick={() => void runAction(() => api.setParam('midiClockSync', on ? 0 : 1), on ? 'Tempo interno' : 'Tempo: MIDI CLOCK externo')}
      title={on ? `Sigue el MIDI Clock externo${active ? ` (${bpm.toFixed(1)} BPM)` : ' — sin señal de reloj'}` : 'EXT: seguir el MIDI Clock de un equipo externo'}>
      <span className="led" aria-hidden="true" />EXT
    </button>
  );
}
