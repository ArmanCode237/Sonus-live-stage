// MT-32 layer (synthesis type 6): the 128 timbres of the emulated Roland MT-32
// (Munt / libmt32emu). Needs the user's own control + PCM ROM dumps.
import { useEffect, useMemo, useState } from 'react';
import { api } from '../../api/client';
import type { Mt32Status } from '../../api/types';
import { useEngine } from '../../store/hooks';
import { runAction } from '../../store/notify';
import { Btn, Empty } from '../../ui/controls';
import { VoicePopover, usePopover } from './VoicePopover';

let statusCache: Mt32Status | null = null;

export function Mt32Browser({ layer }: { layer: number }) {
  const [status, setStatus] = useState<Mt32Status | null>(statusCache);
  const [query, setQuery] = useState('');
  const pop = usePopover<HTMLFieldSetElement>();
  const program = useEngine(s => (s?.params?.synthLayers?.[layer] as { mt32Program?: number } | undefined)?.mt32Program ?? 0);
  useEffect(() => { if (!statusCache) api.mt32Status().then(s => { statusCache = s; setStatus(s); }).catch(() => {}); }, []);

  const sounds = useMemo(() => (status?.sounds ?? []).map((name, i) => ({ name, i }))
    .filter(s => !query.trim() || s.name.toLowerCase().includes(query.trim().toLowerCase())), [status, query]);
  const load = (i: number, name: string) => void runAction(() => api.mt32Load(layer, i), `MT-32 · ${name}`, true);

  const loaded = !!status?.loaded;
  const count = status?.sounds?.length ?? 0;
  const step = (d: number) => { if (loaded && count) { const i = (program + d + count) % count; load(i, status!.sounds[i] ?? ''); } };
  const name = (i: number) => `${i < 64 ? 'A' : 'B'}${String((i % 64) + 1).padStart(2, '0')}`;
  return (
    <fieldset className="group synth-card dx7 voice-card" data-stage="source" ref={pop.ref}><legend>MT-32 · TIMBRE</legend>
      <div className="voice-card__head">
        <div className="dx7__lcd lcd">
          <div className="lcd__bar"><span>ROLAND MT-32 · LA32 (Munt)</span><span>{loaded ? status!.control : 'SIN ROMS'}</span></div>
          <div className="mini-lcd__name">{loaded ? `${name(program)} ${status!.sounds[program] ?? ''}` : '— — —'}</div>
        </div>
        <div className="voice-card__step">
          <Btn small onClick={() => step(-1)} aria-label="Timbre anterior" disabled={!loaded}>◀</Btn>
          <Btn small onClick={() => step(1)} aria-label="Timbre siguiente" disabled={!loaded}>▶</Btn>
        </div>
      </div>
      {loaded ? (
        <div className="row dx7__bar">
          <input className="input grow" type="search" placeholder="Buscar timbre…" aria-label="Buscar timbre MT-32" value={query}
            onChange={e => { setQuery(e.target.value); pop.setOpen(true); }} onFocus={() => { if (query) pop.setOpen(true); }} />
          <Btn small plain led active={pop.open} onClick={() => pop.setOpen(!pop.open)} title="Los 128 timbres del MT-32">TIMBRES ▾</Btn>
        </div>
      ) : (
        <div className="row dx7__bar">
          <p className="mt32__warn-line">{status ? 'Faltan las ROMs del MT-32: la capa no suena.' : 'Comprobando ROMs…'}</p>
          {status && <Btn small plain led active={pop.open} onClick={() => pop.setOpen(!pop.open)}>DÓNDE COLOCARLAS ▾</Btn>}
        </div>
      )}
      <p className="voice-card__hint">Munt (libmt32emu) · LA32, PCM y reverb emulados · el timbre se edita abajo en EDITOR MT-32</p>
      {pop.open && (loaded ? (
        <VoicePopover title={query.trim() ? `RESULTADOS · «${query.trim()}»` : 'TIMBRES · A01–B64'} onClose={() => pop.setOpen(false)}>
          <ul className="dx7__voices" aria-label="Timbres MT-32">
            {sounds.map(s => (
              <li key={s.i}>
                <button type="button" className={`dx7__voice${s.i === program ? ' is-active' : ''}`} onClick={() => load(s.i, s.name)}>
                  <span className="dx7__num">{name(s.i)}</span>
                  <span className="dx7__name">{s.name}</span>
                </button>
              </li>
            ))}
            {sounds.length === 0 && <Empty>Sin resultados.</Empty>}
          </ul>
        </VoicePopover>
      ) : (
        <VoicePopover title="ROMS DEL MT-32" onClose={() => pop.setOpen(false)}>
          <div className="mt32__missing">
            <p className="hint">{status?.message ?? 'Comprobando ROMs…'}</p>
            {status?.folders?.length ? <ul className="mt32__folders">{status.folders.map(f => <li key={f}><code>{f}</code></li>)}</ul> : null}
            <p className="hint">Las ROMs del MT-32 son firmware de Roland y no se incluyen. Con tus propios volcados, esta capa suena como un
              MT-32 real (LA32, PCM, envolventes y reverb emulados por Munt). Los timbres editados y los patches D-50 se guardan
              aunque falten las ROMs, pero solo suenan con ellas.</p>
          </div>
        </VoicePopover>
      ))}
    </fieldset>
  );
}
