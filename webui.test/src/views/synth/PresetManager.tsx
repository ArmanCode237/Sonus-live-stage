// v42 PRESETS of the synth: one place to create, edit, rename, duplicate and delete the user's
// synth presets (whole patches: the 4 layers A–D, macros, modulation and effects).
// It uses the same engine endpoints and browser items as SYNTH · BROWSER (USUARIO), so names,
// favourites, tags and the preset shown on the displays stay in step.
//   CREAR   · desde cero (INIT PATCH, two clicks) or the current sound as a new preset
//   EDITAR  · load a preset ("CARGAR Y EDITAR"), change it in the editor, GUARDAR CAMBIOS
//   GESTIONAR · rename, duplicate, delete (with confirmation)
import { useEffect, useMemo, useState } from 'react';
import { api } from '../../api/client';
import { useSynthSources } from '../../browser/providers';
import { normalise, type BrowserItem } from '../../browser/model';
import { runAction } from '../../store/notify';
import { useEngine } from '../../store/hooks';
import { useSynthPresetRef } from '../../store/synthUserPatch';
import { Modal } from '../../ui/Modal';
import { Btn, Empty } from '../../ui/controls';

type RowMode = { key: string; kind: 'rename' | 'duplicate' | 'delete' } | null;

function InitFromScratch({ onDone }: { onDone: () => void }) {
  const [armed, setArmed] = useState(false);
  useEffect(() => {
    if (!armed) return;
    const t = window.setTimeout(() => setArmed(false), 3000);
    return () => window.clearTimeout(t);
  }, [armed]);
  return (
    <button type="button" className={`init-btn pm__init${armed ? ' is-armed' : ''}`}
      title="Reinicia las 4 capas, macros, modulación y efectos (dos clics). No se guarda hasta GUARDAR."
      onClick={async () => {
        if (!armed) { setArmed(true); return; }
        setArmed(false);
        if (await runAction(() => api.synthInit(), 'Patch nuevo desde cero: edítalo y guárdalo con GUARDAR')) onDone();
      }}>
      {armed ? '¿EMPEZAR DE CERO? CONFIRMA' : 'NUEVO DESDE CERO'}
    </button>
  );
}

export function SynthPresetManager({ onClose }: { onClose: () => void }) {
  const provider = useSynthSources();
  const current = useSynthPresetRef();
  const dirty = useEngine(s => s?.moduleDirty?.[1] ?? false);
  const [query, setQuery] = useState('');
  const [newName, setNewName] = useState('');
  const [mode, setMode] = useState<RowMode>(null);
  const [text, setText] = useState('');
  const [busy, setBusy] = useState<string | null>(null);

  const presets = useMemo(() => provider.items.filter(i => i.origin === 'user')
    .sort((a, b) => a.name.localeCompare(b.name, 'es', { numeric: true, sensitivity: 'base' })), [provider.items]);
  const shown = useMemo(() => {
    const words = normalise(query).split(/\s+/).filter(Boolean);
    return words.length ? presets.filter(p => words.every(w => normalise(`${p.name} ${p.baseCategory} ${p.engine ?? ''}`).includes(w))) : presets;
  }, [presets, query]);
  const loadedUser = current?.kind === 'USER' ? current.name : null;
  const trimmed = newName.trim();
  const taken = presets.some(p => p.name === trimmed);

  const saveNew = async () => {
    if (!trimmed || taken) return;
    if (await runAction(() => api.saveSynthPreset(trimmed), `«${trimmed}» guardado como preset nuevo`)) { setNewName(''); provider.reload(); }
  };
  const saveChanges = async () => {
    if (!loadedUser) return;
    if (await runAction(() => api.saveSynthPreset(loadedUser, true), `Cambios guardados en «${loadedUser}»`)) provider.reload();
  };
  const loadAndEdit = async (p: BrowserItem) => {
    setBusy(p.key);
    const ok = await p.load({ layer: 0 });
    setBusy(null);
    if (ok) onClose();
  };
  const runRow = async (p: BrowserItem) => {
    if (!mode) return;
    const to = text.trim();
    const done = mode.kind === 'delete' ? await p.remove?.()
      : mode.kind === 'rename' ? (to ? await p.rename?.(to) : false)
      : (to ? await p.duplicate?.(to) : false);
    if (done) setMode(null);
  };

  return (
    <Modal title="PRESETS DEL SYNTH" onClose={onClose} wide>
      <div className="pm">
        <div className="pm__side">
          <section className="pm__card" aria-label="Crear">
            <h3 className="pm__title">CREAR</h3>
            <p className="pm__text">Un preset guarda el synth completo: las 4 capas (A–D), macros, modulación, secuenciador y efectos.</p>
            <form className="pm__new" onSubmit={e => { e.preventDefault(); void saveNew(); }}>
              <label className="pm__label" htmlFor="pm-new">GUARDAR EL SONIDO ACTUAL COMO PRESET NUEVO</label>
              <div className="pm__row">
                <input id="pm-new" className="input" maxLength={64} placeholder="Nombre del preset" value={newName} onChange={e => setNewName(e.target.value)} />
                <Btn plain variant="primary" type="submit" disabled={!trimmed || taken}>CREAR</Btn>
              </div>
              {taken && <span className="pm__warn">Ya existe «{trimmed}»: elige otro nombre o usa GUARDAR CAMBIOS.</span>}
            </form>
            <div className="pm__label">O EMPIEZA UN PATCH VACÍO</div>
            <InitFromScratch onDone={onClose} />
          </section>
          <section className="pm__card" aria-label="Editar">
            <h3 className="pm__title">EDITAR</h3>
            {loadedUser ? (
              <>
                <p className="pm__text">Cargado: <b className="pm__name">{loadedUser}</b>{dirty ? <span className="dirty-tag"> ● EDITADO</span> : null}</p>
                <p className="pm__text">Cambia lo que quieras en el editor y guárdalo aquí o con GUARDAR en la barra del patch.</p>
                <Btn plain variant="primary" onClick={() => void saveChanges()} disabled={!dirty} title={dirty ? undefined : 'No hay cambios sin guardar'}>GUARDAR CAMBIOS</Btn>
              </>
            ) : (
              <p className="pm__text">Para editar un preset, pulsa <b>CARGAR Y EDITAR</b> en la lista: se abre en el editor con sus 4 capas. Después vuelve aquí y pulsa GUARDAR CAMBIOS.</p>
            )}
          </section>
        </div>

        <section className="pm__list" aria-label="Mis presets">
          <div className="pm__bar">
            <h3 className="pm__title">MIS PRESETS <span className="pm__count">{presets.length}</span></h3>
            <input className="input pm__search" type="search" placeholder="Buscar…" aria-label="Buscar preset" value={query} onChange={e => setQuery(e.target.value)} />
          </div>
          <div className="pm__rows" role="list">
            {shown.map(p => {
              const open = mode?.key === p.key ? mode : null;
              const isLoaded = p.name === loadedUser;
              return (
                <div key={p.key} role="listitem" className={`pm__item${isLoaded ? ' is-loaded' : ''}`}>
                  <div className="pm__info">
                    <span className="pm__name">{p.name}</span>
                    {isLoaded && <span className="sb__live">EN USO</span>}
                    <span className="pm__meta">{p.engine || '—'}{p.info?.[0] ? ` · basado en ${p.info[0][1]}` : ''}</span>
                  </div>
                  <div className="pm__actions">
                    <Btn plain small variant="primary" disabled={busy === p.key} onClick={() => void loadAndEdit(p)}>{busy === p.key ? 'CARGANDO…' : 'CARGAR Y EDITAR'}</Btn>
                    <Btn plain small onClick={() => { setText(p.name); setMode({ key: p.key, kind: 'rename' }); }}>RENOMBRAR</Btn>
                    <Btn plain small onClick={() => { setText(`${p.name} (copia)`); setMode({ key: p.key, kind: 'duplicate' }); }}>DUPLICAR</Btn>
                    <Btn plain small variant="danger" onClick={() => setMode({ key: p.key, kind: 'delete' })}>BORRAR</Btn>
                  </div>
                  {open && open.kind !== 'delete' && (
                    <form className="pm__inline" onSubmit={e => { e.preventDefault(); void runRow(p); }}>
                      <input className="input" autoFocus maxLength={64} value={text} onChange={e => setText(e.target.value)}
                        aria-label={open.kind === 'rename' ? 'Nuevo nombre' : 'Nombre de la copia'} />
                      <Btn plain small variant="primary" type="submit" disabled={!text.trim()}>{open.kind === 'rename' ? 'RENOMBRAR' : 'DUPLICAR'}</Btn>
                      <Btn plain small onClick={() => setMode(null)}>CANCELAR</Btn>
                    </form>
                  )}
                  {open?.kind === 'delete' && (
                    <div className="pm__inline pm__confirm">
                      <span>¿Borrar «{p.name}»? No se puede deshacer.{isLoaded ? ' El sonido sigue sonando hasta que cargues otro.' : ''}</span>
                      <Btn plain small variant="danger" onClick={() => void runRow(p)}>SÍ, BORRAR</Btn>
                      <Btn plain small onClick={() => setMode(null)}>NO</Btn>
                    </div>
                  )}
                </div>
              );
            })}
            {!shown.length && <Empty>{provider.loading ? 'Cargando…' : presets.length ? 'Ningún preset coincide con la búsqueda.' : 'Aún no hay presets de usuario. Crea uno con el sonido actual o empieza desde cero.'}</Empty>}
          </div>
        </section>
      </div>
    </Modal>
  );
}
