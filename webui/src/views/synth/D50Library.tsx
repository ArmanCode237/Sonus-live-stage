// Roland D-50 patch banks (the user's own sysex dumps under roms/). v38: each D-50 tone
// loads as an editable MT-32 timbre on an LA · MT-32 layer (the same LA32 partials);
// PCM partials are played as synth partials. Shown as a tab of the synth library overlay.
import { useEffect, useMemo, useState } from 'react';
import { api } from '../../api/client';
import type { D50Bank, Mt32Status } from '../../api/types';
import { runAction } from '../../store/notify';
import { Empty, Select } from '../../ui/controls';

let bankCache: D50Bank[] | null = null;

export function D50List() {
  const [banks, setBanks] = useState<D50Bank[] | null>(bankCache);
  const [bankId, setBankId] = useState('');
  const [query, setQuery] = useState('');
  const [mt32, setMt32] = useState<Mt32Status | null>(null);
  useEffect(() => { api.mt32Status().then(setMt32).catch(() => {}); }, []);
  useEffect(() => { if (!bankCache) api.d50Banks().then(r => { bankCache = r.banks; setBanks(r.banks); }).catch(() => setBanks([])); }, []);
  useEffect(() => { if (!bankId && banks?.length) setBankId(banks[0].id); }, [banks, bankId]);
  const bank = banks?.find(b => b.id === bankId);
  const list = useMemo(() => (bank?.patches ?? []).filter(p => {
    const q = query.trim().toLowerCase();
    return !q || `${p.name} ${p.upper} ${p.lower}`.toLowerCase().includes(q);
  }), [bank, query]);
  if (banks === null) return <p className="hint">Buscando bancos…</p>;
  if (banks.length === 0) return <p className="hint">Copia volcados .syx del D-50 en la carpeta <code>roms</code> del proyecto (por ejemplo roms/PN-D50-00).</p>;
  return (
    <div className="browser">
      <div className="browser__bar">
        <input className="input browser__search" type="search" placeholder="Buscar patch o tono…" aria-label="Buscar patch D-50"
          value={query} onChange={e => setQuery(e.target.value)} />
        <Select label="Banco D-50" value={bankId} options={banks.map(b => ({ value: b.id, label: b.name }))} onChange={setBankId} />
        <span className="browser__count">{list.length} / {bank?.patches.length ?? 0}</span>
      </div>
      <p className="hint">Cada tono del patch se carga como un timbre editable de LA · MT-32 (EDITOR MT-32): los parciales sintéticos son fieles; los PCM se tocan como parciales sintéticos (la ROM de ondas del D-50 no está disponible).</p>
      {mt32 && !mt32.loaded && <p className="hint mt32e__warn" role="alert">Sin ROMs del MT-32 los patches D-50 se cargan y se pueden editar, pero no suenan. {mt32.message}</p>}
      <ul className="browser__list">
        {list.map(p => (
          <li key={p.n}>
            <button type="button" className="browser__item" onClick={() => void runAction(() => api.d50Load(bank!.id, p.n), `D-50 · ${p.name}`, true)}>
              <span className="browser__num">{Math.floor((p.n - 1) / 8) + 1}{((p.n - 1) % 8) + 1}</span>
              <span className="browser__name">{p.name}</span>
              <span className="browser__meta">{p.mode} · {p.upper}{p.mode !== 'WHOLE' ? ` / ${p.lower}` : ''}</span>
            </button>
          </li>
        ))}
        {list.length === 0 && <Empty>Sin resultados.</Empty>}
      </ul>
    </div>
  );
}
