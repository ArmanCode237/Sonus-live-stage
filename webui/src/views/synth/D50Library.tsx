// Roland D-50 patches on the LA · MT-32 engine in D-50 mode (PicoFaceD5). v47: ONE D-50 engine.
// A patch always plays natively (both tones, key mode, chorus, EQ and reverb as the D-50 plays
// them) and is edited in D-50 EDIT; the v38 translation into MT-32 timbres is gone.
// - Cartridges: every D-50 bank dump (.syx) under roms/ (project) or <user data>/roms/d50 (user),
//   one per folder; the same bank found twice is listed once.
// - INSTALAR: .syx files or whole folders (each folder = one cartridge) become user cartridges.
// - INIT starts a patch from scratch; GUARDAR writes the edited patch into a user cartridge.
// Synth partials need no ROM; PCM partials need the user's D-50 wave ROMs (roms/d50).
import { useEffect, useMemo, useRef, useState } from 'react';
import { api } from '../../api/client';
import type { D50Bank } from '../../api/types';
import { useEngine } from '../../store/hooks';
import { notify, runAction } from '../../store/notify';
import { Btn, Empty, Select } from '../../ui/controls';

type BankData = { banks: D50Bank[]; pcmLoaded: boolean; pcmMessage: string; userFolder: string };
let bankCache: BankData | null = null;
const NEW = '__new__';
const toHex = (bytes: Uint8Array) => Array.from(bytes, b => b.toString(16).padStart(2, '0')).join('');
const CHARSET = ' ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-';
const cleanName = (s: string) => s.replace(/\.syx$/i, '').replace(/[^A-Za-z0-9 _-]/g, '').trim().slice(0, 40);
const slotLabel = (n: number) => `${Math.floor((n - 1) / 8) + 1}${((n - 1) % 8) + 1}`;

/** What the patch needs from the D-50 wave ROM: nothing, some partials, or every partial. */
export function d50PcmNeed(p: { pcm?: number; partials?: number }): 'none' | 'some' | 'all' {
  const pcm = p.pcm ?? 0, on = p.partials ?? 0;
  if (!pcm) return 'none';
  return (pcm & on) === on ? 'all' : 'some';
}

/** Patch name stored in the layer's D-50 patch (bytes 384-401). */
function patchNameFromHex(hex: string | undefined): string {
  if (!hex || hex.length !== 896) return '';
  let s = '';
  for (let i = 384; i < 402; i++) s += CHARSET[parseInt(hex.slice(i * 2, i * 2 + 2), 16)] ?? ' ';
  return s.trimEnd();
}

export function D50List({ layer = 0 }: { layer?: number }) {
  const [data, setData] = useState(bankCache);
  const [bankId, setBankId] = useState('');
  const [query, setQuery] = useState('');
  const [saving, setSaving] = useState(false);
  const [target, setTarget] = useState('');
  const [newCart, setNewCart] = useState('MIS PATCHES');
  const [slot, setSlot] = useState(1);
  const [name, setName] = useState('');
  const fileRef = useRef<HTMLInputElement>(null);
  const folderRef = useRef<HTMLInputElement>(null);
  // A layer holding a native D-50 patch carries d50Patch (448 bytes as hex) and d50Name.
  const layerD50 = useEngine(s => (s?.params?.synthLayers?.[layer] as { d50Patch?: string; d50Name?: string } | undefined));
  const onLayer = layerD50?.d50Patch ? (layerD50.d50Name || patchNameFromHex(layerD50.d50Patch)) : '';

  const reload = () => api.d50Banks().then(r => {
    bankCache = { banks: r.banks, pcmLoaded: !!r.pcmLoaded, pcmMessage: r.pcmMessage ?? '', userFolder: r.userFolder ?? '' };
    setData(bankCache);
    return bankCache;
  }).catch(() => { setData({ banks: [], pcmLoaded: false, pcmMessage: '', userFolder: '' }); return null; });
  useEffect(() => { if (!bankCache) void reload(); }, []);
  // Folder picking: React has no typed prop for it.
  useEffect(() => { folderRef.current?.setAttribute('webkitdirectory', ''); }, []);
  const banks = data?.banks ?? null;
  useEffect(() => { if (!bankId && banks?.length) setBankId(banks[0].id); }, [banks, bankId]);
  const writable = useMemo(() => (banks ?? []).filter(b => b.writable), [banks]);
  const bank = banks?.find(b => b.id === bankId);
  const list = useMemo(() => (bank?.patches ?? []).filter(p => {
    const q = query.trim().toLowerCase();
    return !q || `${p.name} ${p.upper} ${p.lower}`.toLowerCase().includes(q);
  }), [bank, query]);

  // v48: the patch goes into THIS layer (the D-50 is a layer engine); the other layers stay.
  const load = (n: number, label: string) => void runAction(() => api.d50Load(bank!.id, n, layer), `D-50 · ${label} · capa ${'ABCD'[layer]}`, true);
  const init = () => void runAction(() => api.d50Init(layer), `D-50 · INIT PATCH en la capa ${'ABCD'[layer]}: edítalo en D-50 EDIT`, true);

  const openSave = () => {
    setSaving(s => !s);
    setName(onLayer || 'NEW PATCH');
    setTarget(t => t || (writable[0]?.name ?? NEW));
  };
  const save = async () => {
    const cartridge = target === NEW ? cleanName(newCart) : target;
    if (!cartridge) { notify('Escribe el nombre del cartucho', 'error'); return; }
    const r = await runAction(() => api.d50Save(layer, cartridge, slot, name), `Guardado en ${cartridge} · ${slotLabel(slot)}`);
    if (r?.ok) {
      setSaving(false);
      await reload();
      setBankId(r.bank);
      setTarget(cartridge);
    }
  };

  /** Installs .syx files; with a folder, each .syx takes the name of the folder that holds it. */
  const install = async (files: FileList | null) => {
    if (!files?.length) return;
    let done = 0, last = '';
    for (const file of Array.from(files)) {
      if (!/\.syx$/i.test(file.name)) continue;
      const parts = (file.webkitRelativePath || '').split('/').filter(Boolean);
      const folder = parts.length > 1 ? parts[parts.length - 2] : '';
      const cart = cleanName(folder && !/^(patches|roms|d50)$/i.test(folder) ? folder : file.name);
      const bytes = new Uint8Array(await file.arrayBuffer());
      try {
        const r = await api.d50Install(cart, toHex(bytes));
        if (r.ok) { done++; last = r.name; }
      } catch (e) {
        notify(`${cart}: ${e instanceof Error ? e.message : 'no se pudo instalar'}`, 'error');
      }
    }
    if (fileRef.current) fileRef.current.value = '';
    if (folderRef.current) folderRef.current.value = '';
    if (!done) { notify('No se instaló ningún cartucho (.syx del D-50)', 'error'); return; }
    notify(done === 1 ? `Cartucho ${last} instalado` : `${done} cartuchos instalados`, 'ok');
    const fresh = await reload();
    const hit = fresh?.banks.find(b => b.writable && b.name === last);
    if (hit) setBankId(hit.id);
  };

  if (banks === null) return <p className="hint">Buscando cartuchos…</p>;
  const pcmLoaded = !!data?.pcmLoaded;
  return (
    <div className="browser d50-lib">
      <div className="browser__bar">
        <Select label="Cartucho D-50" value={bankId} options={banks.map(b => ({ value: b.id, label: `${b.writable ? '★ ' : ''}${b.name}` }))}
          onChange={v => { setBankId(v); setQuery(''); }} />
        <input className="input browser__search" type="search" placeholder="Buscar patch o tono…" aria-label="Buscar patch D-50"
          value={query} onChange={e => setQuery(e.target.value)} />
        <span className="browser__count">{list.length} / {bank?.patches.length ?? 0}</span>
      </div>
      <div className="row d50-lib__tools">
        <Btn small onClick={init} title="Patch nuevo desde cero en esta capa (WHOLE, dos parciales SAW, filtro abierto): edítalo en D-50 EDIT y guárdalo con GUARDAR…">INIT</Btn>
        <Btn small variant={saving ? 'primary' : 'panel'} disabled={!onLayer} onClick={openSave}
          title={onLayer ? 'Guarda el patch de esta capa (con tus ediciones) en un cartucho de usuario' : 'Carga o crea un patch D-50 en esta capa para guardarlo'}>GUARDAR…</Btn>
        <Btn small onClick={() => fileRef.current?.click()} title="Instala uno o varios bancos .syx del D-50 como cartuchos de usuario">INSTALAR .SYX</Btn>
        <Btn small onClick={() => folderRef.current?.click()} title="Elige una carpeta: cada carpeta con un .syx dentro se instala como un cartucho con su nombre">INSTALAR CARPETA</Btn>
        <input ref={fileRef} type="file" accept=".syx" multiple hidden onChange={e => void install(e.target.files)} />
        <input ref={folderRef} type="file" multiple hidden onChange={e => void install(e.target.files)} />
      </div>
      {saving && (
        <div className="row d50-lib__save" role="group" aria-label="Guardar patch D-50">
          <Select label="Cartucho" value={target} options={[...writable.map(b => ({ value: b.name, label: `★ ${b.name}` })), { value: NEW, label: 'NUEVO CARTUCHO…' }]}
            onChange={setTarget} />
          {target === NEW && <input className="input" aria-label="Nombre del cartucho nuevo" value={newCart} maxLength={40} onChange={e => setNewCart(e.target.value)} />}
          <Select label="Posición" value={slot} options={Array.from({ length: 64 }, (_, i) => {
            const b = writable.find(x => x.name === target);
            const p = b?.patches[i];
            return { value: i + 1, label: `${slotLabel(i + 1)}${p ? ` · ${p.name}` : ''}` };
          })} onChange={v => setSlot(Number(v))} />
          <input className="input" aria-label="Nombre del patch" value={name} maxLength={18}
            onChange={e => setName(e.target.value.replace(/[^A-Za-z0-9 -]/g, ''))} />
          <Btn small variant="primary" onClick={() => void save()}>GUARDAR</Btn>
        </div>
      )}
      {banks.length === 0
        ? <p className="hint">No hay cartuchos. Usa INSTALAR .SYX o INSTALAR CARPETA, o copia tus carpetas de cartuchos a <code>{data?.userFolder || 'roms/d50'}</code>.</p>
        : !pcmLoaded && <p className="hint">Sin la ROM de ondas del D-50 (roms/d50) las parciales PCM quedan mudas: PCM marca los patches afectados.</p>}
      <ul className="browser__list">
        {list.map(p => {
          const need = !pcmLoaded ? d50PcmNeed(p) : 'none';
          return (
            <li key={p.n}>
              <button type="button" className={`browser__item${p.name === onLayer ? ' is-current' : ''}`} onClick={() => load(p.n, p.name)}
                title={need === 'all' ? 'Solo parciales PCM: necesita la ROM de ondas del D-50' : need === 'some' ? 'Algunas parciales PCM quedan mudas sin la ROM de ondas' : undefined}>
                <span className="browser__num">{slotLabel(p.n)}</span>
                <span className="browser__name">{p.name}</span>
                {need !== 'none' && <span className={`d50-pcm-tag${need === 'all' ? ' is-mute' : ''}`}>{need === 'all' ? 'PCM · MUDO' : 'PCM'}</span>}
                <span className="browser__meta">{p.mode} · {p.upper}{!p.mode.startsWith('WHOLE') ? ` / ${p.lower}` : ''}</span>
              </button>
            </li>
          );
        })}
        {banks.length > 0 && list.length === 0 && <Empty>Sin resultados.</Empty>}
      </ul>
    </div>
  );
}
