// Library: sample sources & PCM cache, Sounds of every module, piano Performances.
import { useCallback, useEffect, useState } from 'react';
import { api } from '../../api/client';
import { chooseSamplePath, hasNativeSamplePicker } from '../../api/nativePicker';
import type { CacheUsage, SampleLibraryStatus, SoundSummary } from '../../api/types';
import { notify, runAction } from '../../store/notify';
import { PianoPerformances } from '../shared/PianoPerformances';
import { Btn, Empty, Field, Panel, Row, Segmented } from '../../ui/controls';
import { Modal } from '../../ui/Modal';

const bytes = (b: number) => {
  const f = (v: number, d: number) => v.toLocaleString('es', { maximumFractionDigits: d });
  return b >= 1e9 ? `${f(b / 1e9, 1)} GB` : b >= 1e6 ? `${f(b / 1e6, 0)} MB` : `${f(Math.max(b, 0) / 1e3, 0)} KB`;
};

/** Cache storage: how much is used and what no sample in use needs any more. */
function CacheStorage({ running, revision, onStarted }: { running: boolean; revision: number; onStarted: () => void }) {
  const [usage, setUsage] = useState<CacheUsage | null>(null);
  const [busy, setBusy] = useState(false);
  const [confirmAll, setConfirmAll] = useState(false);
  const refresh = useCallback((rescan = false) => { api.sampleLibraryCache(rescan).then(r => setUsage(r.cache)).catch(() => setUsage(null)); }, []);
  // Measured again whenever a preparation ends (it also removes unused caches).
  useEffect(() => { if (!running) refresh(); }, [running, revision, refresh]);
  const clean = async (mode: 'unused' | 'all') => {
    setBusy(true); setConfirmAll(false);
    try {
      const r = await runAction(() => api.sampleLibraryCacheClean(mode, mode === 'all'));
      if (r) {
        setUsage(r.cache);
        notify(`${r.message}${r.cache.removedBytes ? ` · ${bytes(r.cache.removedBytes)} liberados` : ''}`, 'ok');
        if (r.regenerating) onStarted();
      }
    } finally { setBusy(false); refresh(); }
  };
  const unused = usage ? usage.unusedBytes + usage.tempBytes : 0;
  const unusedFiles = usage ? usage.unusedFiles + usage.tempFiles : 0;
  return (
    <>
      <div className="cache-usage" aria-label="Uso de la caché">
        {usage ? <>
          <span><b>{bytes(usage.bytes)}</b> en {usage.files} archivos</span>
          <span>en uso {bytes(usage.usedBytes)}</span>
          <span className={unusedFiles ? 'cache-usage__warn' : ''}>{unusedFiles ? `sin uso ${bytes(unused)} (${unusedFiles})` : 'sin restos'}</span>
          <span>libre en disco {bytes(usage.freeBytes)}</span>
        </> : <span>Midiendo la caché…</span>}
      </div>
      <Row>
        <Btn plain disabled={running || busy || !unusedFiles} onClick={() => void clean('unused')}
          title="Borra la caché de samples eliminados o movidos, duplicados y restos temporales">LIBERAR SIN USO</Btn>
        <Btn plain variant="danger" disabled={running || busy || !usage?.files} onClick={() => setConfirmAll(true)}>BORRAR Y REGENERAR…</Btn>
      </Row>
      <p className="hint">PREPARAR BIBLIOTECA también borra la caché que ya ningún sample necesita (archivos eliminados, carpetas movidas, duplicados).
        Los samples originales nunca se modifican.</p>
      {confirmAll && usage && (
        <Modal title="BORRAR Y REGENERAR LA CACHÉ" onClose={() => setConfirmAll(false)}>
          <div className="form">
            <p>Se borrarán los {usage.files} archivos de caché ({bytes(usage.bytes)}) y se preparará de nuevo toda la biblioteca
              y los samples que usan tus programas, sonidos y performances.</p>
            <p className="hint">Los samples originales no se tocan. Mientras se regenera, la primera carga de cada instrumento
              será más lenta (se decodifica desde el original). Puede tardar varios minutos con bibliotecas grandes.</p>
            <Row>
              <span className="grow" />
              <Btn plain onClick={() => setConfirmAll(false)}>CANCELAR</Btn>
              <Btn plain variant="danger" autoFocus onClick={() => void clean('all')}>BORRAR Y REGENERAR</Btn>
            </Row>
          </div>
        </Modal>
      )}
    </>
  );
}

function Sources() {
  const [status, setStatus] = useState<SampleLibraryStatus | null>(null);
  const [error, setError] = useState('');
  const [path, setPath] = useState('');
  const [pickerBusy, setPickerBusy] = useState(false);
  const [type, setType] = useState<'root' | 'file'>('root');
  const [cacheDir, setCacheDir] = useState<string | null>(null);
  const [oldRoot, setOldRoot] = useState('');
  const [newRoot, setNewRoot] = useState('');
  const [cacheRevision, setCacheRevision] = useState(0);
  const load = useCallback(() => api.sampleLibraryStatus().then(s => { setStatus(s); setError(''); }).catch(e => setError((e as Error).message)), []);
  useEffect(() => { void load(); }, [load]);
  const running = status?.progress?.running ?? false;
  useEffect(() => {
    if (!running) return;
    const t = setInterval(() => void load(), 700);
    return () => clearInterval(t);
  }, [running, load]);

  const pick = async (kind: 'folder' | 'file', onPicked: (value: string) => void) => {
    setPickerBusy(true);
    try {
      const selected = await chooseSamplePath(kind);
      if (selected !== null) onPicked(selected);
    } catch (e) {
      notify(`No se pudo abrir el explorador: ${(e as Error).message}`, 'error');
    } finally { setPickerBusy(false); }
  };
  const nativePicker = hasNativeSamplePicker();
  const add = async () => {
    const r = await runAction(() => api.sampleLibrarySource('add', type, path.trim()), 'Fuente añadida');
    if (r) { setPath(''); void load(); }   // reload the full status (never trust a partial reply)
  };
  const remove = async (kind: 'root' | 'file', p: string) => { const r = await runAction(() => api.sampleLibrarySource('remove', kind, p), 'Fuente eliminada'); if (r) void load(); };
  // The relocation copies reusable caches to the new paths; the old copies are then
  // duplicates nobody uses, so they are freed straight away.
  const relocate = async () => {
    if (!await runAction(() => api.sampleLibraryRelocate(oldRoot.trim(), newRoot.trim()), 'Referencias reparadas')) return;
    const r = await api.sampleLibraryCacheClean('unused', false).catch(() => null);
    if (r?.cache.removedBytes) notify(`${bytes(r.cache.removedBytes)} de caché duplicada liberados`, 'ok');
    setCacheRevision(v => v + 1);
    void load();
  };
  const progress = status?.progress;
  const pct = progress && progress.total > 0 ? Math.round((progress.done / progress.total) * 100) : 0;
  const sources = [...(status?.configuration.roots ?? []).map(p => ['root', p] as const), ...(status?.configuration.files ?? []).map(p => ['file', p] as const)];

  return (
    <Panel title="SAMPLE SOURCES · PCM CACHE" className="lib-sources">
      {error && <Empty>{error}</Empty>}
      <form className="row" onSubmit={e => { e.preventDefault(); if (path.trim()) void add(); }}>
        <Segmented label="Tipo de fuente" options={['CARPETA', 'ARCHIVO']} value={type === 'root' ? 0 : 1} onChange={i => setType(i === 0 ? 'root' : 'file')} />
        <input className="input grow" placeholder={type === 'root' ? 'Ruta absoluta de una carpeta, p. ej. D:\\Samples' : 'Ruta absoluta de un .npno, .nsmp, .sf2 o .sfz'}
          value={path} onChange={e => setPath(e.target.value)} aria-label="Ruta de la fuente" />
        {nativePicker && <Btn plain type="button" disabled={pickerBusy} onClick={() => void pick(type === 'root' ? 'folder' : 'file', setPath)}
          title={type === 'root' ? 'Seleccionar carpeta de samples' : 'Seleccionar archivo de samples'}>EXPLORAR…</Btn>}
        <Btn plain variant="primary" type="submit" disabled={!path.trim()}>AÑADIR</Btn>
      </form>
      <ul className="list">
        {sources.map(([kind, p]) => (
          <li key={kind + p} className="list__row">
            <span className="list__main list__main--static" title={p}><span className="tag">{kind === 'root' ? 'CARPETA' : 'ARCHIVO'}</span><span className="list__path">{p}</span></span>
            <button type="button" className="icon-btn" aria-label={`Quitar ${p}`} onClick={() => remove(kind, p)}>×</button>
          </li>
        ))}
        {status && sources.length === 0 && <Empty>Solo se usa la carpeta de samples por defecto. Los originales nunca se copian.</Empty>}
      </ul>
      <div className="progress" aria-label="Preparación de la caché">
        <div className="progress__bar"><div style={{ width: `${pct}%` }} /></div>
        <span className="progress__text">
          {running ? `${progress?.done}/${progress?.total} · ${progress?.current ?? ''}` : progress && progress.total > 0 ? `Terminado: ${progress.done}/${progress.total}${progress.failed ? ` · ${progress.failed} con error` : ''}` : 'Caché inactiva'}
        </span>
      </div>
      {progress?.lastError && <p className="hint hint--error">{progress.lastError}</p>}
      <Row>
        <Btn plain variant="primary" disabled={running} onClick={() => runAction(() => api.sampleLibraryPrepare()).then(r => {
          if (r) notify(`Preparación iniciada${r.cache?.removedBytes ? ` · ${bytes(r.cache.removedBytes)} de caché sin uso liberados` : ''}`, 'ok');
          void load();
        })}>PREPARAR BIBLIOTECA</Btn>
        <Btn plain disabled={!running} onClick={() => runAction(() => api.sampleLibraryCancel(), 'Cancelado').then(() => load())}>CANCELAR</Btn>
      </Row>
      <CacheStorage running={running} revision={cacheRevision} onStarted={() => void load()} />
      <form className="row" onSubmit={e => { e.preventDefault(); if (cacheDir?.trim()) void runAction(() => api.sampleLibraryCacheDir(cacheDir.trim()), 'Carpeta de caché actualizada').then(() => { setCacheDir(null); void load(); }); }}>
        <Field label="Caché PCM16">
          <div className="path-field">
            <input className="input" value={cacheDir ?? status?.configuration.cacheDir ?? ''} onChange={e => setCacheDir(e.target.value)} aria-label="Carpeta de la caché PCM16" />
            {nativePicker && <Btn plain type="button" disabled={pickerBusy} onClick={() => void pick('folder', setCacheDir)} title="Seleccionar la carpeta de la caché">EXPLORAR…</Btn>}
          </div>
        </Field>
        <Btn plain type="submit" disabled={cacheDir === null}>GUARDAR</Btn>
      </form>
      <details className="details">
        <summary>Reubicar una carpeta movida o renombrada</summary>
        <form className="form" onSubmit={e => { e.preventDefault(); void relocate(); }}>
          {/* One EXPLORAR per path field. The previous folder may no longer exist: then type its path. */}
          <Field label="Carpeta anterior">
            <div className="path-field">
              <input className="input" value={oldRoot} onChange={e => setOldRoot(e.target.value)} placeholder="D:\Samples Antiguos" aria-label="Carpeta anterior" />
              {nativePicker && <Btn plain type="button" disabled={pickerBusy} onClick={() => void pick('folder', setOldRoot)}
                title="Seleccionar la carpeta anterior (si ya no existe, escribe su ruta)">EXPLORAR…</Btn>}
            </div>
          </Field>
          <Field label="Carpeta actual">
            <div className="path-field">
              <input className="input" value={newRoot} onChange={e => setNewRoot(e.target.value)} placeholder="D:\Samples Nuevos" aria-label="Carpeta actual" />
              {nativePicker && <Btn plain type="button" disabled={pickerBusy} onClick={() => void pick('folder', setNewRoot)}
                title="Seleccionar la carpeta donde están ahora los samples">EXPLORAR…</Btn>}
            </div>
          </Field>
          <Row><Btn plain variant="primary" type="submit" disabled={!oldRoot.trim() || !newRoot.trim() || running}>REPARAR REFERENCIAS</Btn></Row>
        </form>
      </details>
    </Panel>
  );
}

const MODULES = ['piano', 'synth', 'organ'] as const;

function SoundsManager() {
  const [module, setModule] = useState(0);
  const [sounds, setSounds] = useState<SoundSummary[] | null>(null);
  const [error, setError] = useState('');
  const [name, setName] = useState('');
  const [category, setCategory] = useState('');
  // Piano Sounds have no layer of their own: they load into the layer chosen here.
  const [target, setTarget] = useState(0);
  const mod = MODULES[module];
  const piano = mod === 'piano';
  const reload = useCallback(() => { api.sounds(mod).then(r => setSounds(r.sounds)).catch(e => setError((e as Error).message)); }, [mod]);
  useEffect(() => { setSounds(null); reload(); }, [reload]);
  const save = async () => {
    if (await runAction(() => api.saveSound({ module: mod, name: name.trim(), category: category.trim() || undefined }), `«${name.trim()}» guardado`)) { setName(''); reload(); }
  };
  const act = async (fn: () => Promise<unknown>, msg: string) => { if (await runAction(fn, msg)) reload(); };
  return (
    <Panel title="SOUNDS" className="lib-sounds" actions={<Segmented label="Módulo" options={['PIANO', 'SYNTH', 'ORGAN']} value={module} onChange={setModule} />}>
      {piano ? (
        <>
          <p className="hint">Un sonido de piano es un sample con sus ajustes: se guarda desde el editor de la capa (GUARDAR SONIDO).
            Las 5 capas juntas se guardan como Performance. ◆ = sonido principal del sample.</p>
          <div className="row lib-sounds__target">
            <span className="field__label">CARGAR EN LA CAPA</span>
            <Segmented label="Cargar en la capa" options={['L1', 'L2', 'L3', 'L4', 'L5']} value={target} onChange={setTarget} />
          </div>
        </>
      ) : (
        <form className="row" onSubmit={e => { e.preventDefault(); if (name.trim()) void save(); }}>
          <input className="input grow" placeholder={`Guardar ${mod.toUpperCase()} actual como Sound…`} maxLength={64} value={name} onChange={e => setName(e.target.value)} aria-label="Nombre del Sound" />
          <input className="input" placeholder="Categoría" maxLength={64} value={category} onChange={e => setCategory(e.target.value)} aria-label="Categoría" />
          <Btn variant="primary" type="submit" disabled={!name.trim()}>GUARDAR</Btn>
        </form>
      )}
      {error && <Empty>{error}</Empty>}
      {sounds && sounds.length === 0 && <Empty>No hay sonidos de {mod}.</Empty>}
      <ul className="list list--scroll">
        {sounds?.map(s => {
          const layerSound = piano && s.scope === 'layer' && !s.legacy;
          return (
          <li key={s.id} className="list__row">
            <button type="button" className="list__main" title={layerSound ? `Cargar en L${target + 1}` : s.legacy ? 'Instantánea antigua de las 5 capas' : undefined}
              onClick={() => act(() => api.loadSound(s.id, layerSound ? target : undefined), layerSound ? `«${s.name}» → L${target + 1}` : `«${s.name}» cargado`)}>
              <span>{s.defaultForSource ? '◆ ' : ''}{s.name}</span>
              <span className="muted">{[s.legacy ? 'LEGADO · 5 CAPAS' : '', s.category, s.sourceFile ?? s.instruments?.[0]].filter(Boolean).join(' · ')}</span>
            </button>
            {layerSound && !s.defaultForSource && <Btn small onClick={() => act(() => api.setDefaultSound(s.id), 'Sonido principal del sample')} title="Hacerlo el sonido principal de su sample (el que muestra el browser)">PRINCIPAL</Btn>}
            <Btn small onClick={() => act(() => api.duplicateSound(s.id, `${s.name} copy`), 'Duplicado')}>DUP</Btn>
            <button type="button" className="icon-btn" aria-label={`Eliminar ${s.name}`} onClick={() => act(() => api.deleteSound(s.id), `«${s.name}» eliminado`)}>×</button>
          </li>
          );
        })}
      </ul>
    </Panel>
  );
}

/** Backup of programs.json: export downloads the 8 slots, import replaces them. */
function ProgramsBackup() {
  const exportPrograms = async () => {
    const programs = await runAction(() => api.programs());
    if (!programs) return;
    const blob = new Blob([JSON.stringify({ programs }, null, 2)], { type: 'application/json' });
    const link = Object.assign(document.createElement('a'), {
      href: URL.createObjectURL(blob), download: `live-stage-programs-${new Date().toISOString().slice(0, 10)}.json`,
    });
    link.click();
    URL.revokeObjectURL(link.href);
  };
  const importPrograms = async (file: File | undefined) => {
    if (!file) return;
    let data: unknown;
    try { data = JSON.parse(await file.text()); } catch { notify('El archivo no es JSON válido', 'error'); return; }
    await runAction(() => api.importPrograms(data), 'Programas importados (8 slots reemplazados)');
  };
  return (
    <Row wrap className="backup">
      <span className="subhead">GLOBAL PROGRAMS</span>
      <Btn small onClick={exportPrograms}>EXPORTAR JSON</Btn>
      <label className="btn btn--panel btn--sm">IMPORTAR JSON
        <input type="file" accept="application/json,.json" hidden onChange={e => { void importPrograms(e.target.files?.[0]); e.target.value = ''; }} />
      </label>
      <span className="hint">Importar reemplaza los 8 slots (un archivo antiguo de 16 aporta sus 8 primeros).</span>
    </Row>
  );
}

export default function LibraryView() {
  return (
    <div className="view view--library">
      <Sources />
      <SoundsManager />
      <PianoPerformances className="lib-perf"><ProgramsBackup /></PianoPerformances>
    </div>
  );
}
