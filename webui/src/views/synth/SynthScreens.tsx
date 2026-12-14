// OLED displays of the synth editor (visual only): oscillator waveform, filter
// response and LFO shape. They read the layer parameters and redraw as knobs move.
import { useEffect, useMemo, useRef, useState } from 'react';
import { api } from '../../api/client';
import type { WavetablePreview, WavetablePreviewQuery } from '../../api/types';
import { SYNTH_FILTER_TYPES, SYNTH_LFO_WAVES, SYNTH_SYNTHESIS_TYPES, SYNTH_WAVES } from '../../data/constants';
import { useWavetables } from '../../store/wavetables';
import { useParam } from '../../store/hooks';

const W = 200, H = 64;
const pv = (id: string, fallback: number) => useParam(id).value ?? fallback;   // eslint-disable-line react-hooks/rules-of-hooks

function Screen({ title, info, message, children, className = '', controls, axis = true, onPointerDown, hint }: { title: string; info?: string; message?: string; children: React.ReactNode; className?: string; controls?: React.ReactNode; axis?: boolean; onPointerDown?: (e: React.PointerEvent<HTMLDivElement>) => void; hint?: string }) {
  return (
    <div className={`synth-screen ${className}`} onPointerDown={onPointerDown} title={hint}>
      {controls}
      <div className="synth-screen__bar"><span>{title}</span>{info && <span title={info}>{info}</span>}</div>
      {message && <div className="synth-screen__message">{message}</div>}
      <svg className="synth-screen__svg" viewBox={`0 0 ${W} ${H}`} preserveAspectRatio="none" aria-hidden="true">
        {axis && <line className="synth-screen__axis" x1={0} x2={W} y1={H / 2} y2={H / 2} />}
        {children}
      </svg>
    </div>
  );
}

// ---------------------------------------------------------------- oscillator
const frac = (x: number) => x - Math.floor(x);
function waveSample(type: number, p: number, pw: number): number {
  switch (type) {
    case 1: case 11: case 21: case 35: return frac(p) < pw ? 1 : -1;               // pulse family
    case 2: case 28: return 1 - 4 * Math.abs(frac(p) - .5);                        // triangle
    case 3: case 15: return Math.sin(2 * Math.PI * p);                             // sine
    case 4: case 33: return ((2 * frac(p) - 1) + (2 * frac(p * 1.01 + .3) - 1) * .7 + (2 * frac(p * .99 + .6) - 1) * .7) / 2.4;
    case 5: case 34: return Math.sin(p * 91.7) * Math.cos(p * 37.3);               // noise
    case 18: case 23: return .6 * Math.sin(2 * Math.PI * p) + .3 * Math.sin(4 * Math.PI * p) + .15 * Math.sin(6 * Math.PI * p);
    default: return 2 * frac(p) - 1;                                               // saw-based
  }
}

/** v39: what the WAVETABLE oscillator plays, from the engine (spectral morph and phase
 *  distortion applied). Results are cached by query; requests are debounced while a knob
 *  moves and the last answer stays on screen until the new one arrives (no flicker). */
const previewCache = new Map<string, WavetablePreview>();
function usePreview(q: WavetablePreviewQuery | null): WavetablePreview | undefined {
  const r2 = (v: number | undefined) => (v ?? 0).toFixed(2);
  const key = q ? `${q.index}:${r2(q.position)}:${q.spec ?? 0}:${r2(q.specAmt)}:${q.dist ?? 0}:${r2(q.distAmt)}:${r2(q.distPhase)}:${q.stack ?? 0}` : '';
  const last = useRef<WavetablePreview | undefined>(undefined);
  const [, bump] = useState(0);
  useEffect(() => {
    if (!q || previewCache.has(key)) return;
    let live = true;
    const t = window.setTimeout(() => {
      api.synthWavetablePreview(q)
        .then(r => {
          if (!r.ok || !r.points.length) return;
          if (previewCache.size > 240) previewCache.delete(previewCache.keys().next().value as string);
          previewCache.set(key, r);
          if (live) bump(n => n + 1);
        })
        .catch(() => { /* engine offline: the name stays on screen */ });
    }, 90);
    return () => { live = false; window.clearTimeout(t); };
  }, [key]);   // eslint-disable-line react-hooks/exhaustive-deps
  if (!q) return undefined;
  const hit = previewCache.get(key);
  if (hit) last.current = hit;
  return hit ?? last.current;
}
const tableAt = (pts: number[], p: number) => {
  const x = frac(p) * pts.length, i = Math.floor(x), w = x - i;
  return pts[i % pts.length] * (1 - w) + pts[(i + 1) % pts.length] * w;
};

/** OSC screen views of a table: the cycle, every frame in perspective, the harmonics. */
const WAVE_VIEWS = ['2D', '3D', 'ESPECTRO'] as const;
let lastWaveView = 0;   // kept across layers and remounts

/** 3D: the table's cycles back to front (first frame in front), the current one lit. */
function stackPaths(stack: number[][], current: number[], position: number) {
  let peak = 1e-3;
  for (const c of stack) for (const v of c) peak = Math.max(peak, Math.abs(v));
  for (const v of current) peak = Math.max(peak, Math.abs(v));
  const n = stack.length;
  const at = (d: number) => ({ x: 8 + d * 44, y: H - 15 - d * 30 });
  const cyc = (pts: number[], d: number, steps: number) => {
    const o = at(d);
    let path = '';
    for (let i = 0; i <= steps; i++) {
      const v = tableAt(pts, i / steps) / peak;
      path += `${i ? 'L' : 'M'}${(o.x + (i / steps) * 142).toFixed(1)} ${(o.y - v * 11).toFixed(1)}`;
    }
    return path;
  };
  const back = [] as { d: string; o: number }[];
  for (let j = n - 1; j >= 0; j--) { const d = n > 1 ? j / (n - 1) : 0; back.push({ d: cyc(stack[j], d, 64), o: .18 + .4 * (1 - d) }); }
  return { back, front: cyc(current, Math.min(1, Math.max(0, position)), 128) };
}

/** ESPECTRO: harmonics 1..64 in dB (0 dB = the loudest one, floor -60 dB). */
function spectrumPath(h: number[]) {
  const max = Math.max(1e-6, ...h), bw = W / h.length;
  let d = '';
  h.forEach((a, k) => {
    const db = a > 0 ? Math.max(-60, 20 * Math.log10(a / max)) : -60;
    const top = 14 + (1 - (db + 60) / 60) * (H - 16);
    if (top < H - 1) d += `M${(k * bw + .4).toFixed(1)} ${H}V${top.toFixed(1)}H${((k + 1) * bw - .4).toFixed(1)}V${H}Z`;
  });
  return d;
}

/** Two cycles of what the layer's oscillator actually plays (v37: the same rules as the
 *  engine / oscUsage.ts — the mixer is drawn only on waveforms that read it). v39: a table
 *  can also be seen in 3D (all its frames) or as a spectrum. */
export function WaveScreen({ L }: { L: string }) {
  const type = Math.round(pv(`${L}synthType`, 0));
  const wave = Math.round(pv(`${L}wave`, 0));
  const saw = pv(`${L}saw`, 1), pulse = pv(`${L}pulse`, 0), sub = pv(`${L}sub`, 0), noise = pv(`${L}noise`, 0), pw = pv(`${L}pw`, .5);
  const osc2 = pv(`${L}osc2`, 0), semi = pv(`${L}osc2Semi`, 0);
  const osc2Wave = Math.round(pv(`${L}osc2Wave`, 0));
  const table = Math.round(pv(`${L}wtIdx`, 0)), morph = pv(`${L}wtMorph`, 0);
  const spec = Math.round(pv(`${L}wtSpecType`, 0)), specAmt = pv(`${L}wtSpecAmt`, .5);
  const dist = Math.round(pv(`${L}wtDistType`, 0)), distAmt = pv(`${L}wtDistAmt`, .5), distPhase = pv(`${L}wtDistPhase`, 0);
  const usesTable = type === 2 || (type === 0 && wave === 6);
  const tables = useWavetables();
  const frames = tables[table]?.frames ?? 1;
  const morphParam = useParam(`${L}wtMorph`);
  // v39: drag the screen up / down to move POSICIÓN (like Vital's wavetable display).
  const dragPosition = (e: React.PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0 || (e.target as HTMLElement).closest('button')) return;
    const el = e.currentTarget, startY = e.clientY, start = morphParam.value ?? 0;
    el.setPointerCapture(e.pointerId);
    const move = (ev: PointerEvent) => morphParam.set(Math.min(1, Math.max(0, start + (startY - ev.clientY) / (ev.shiftKey ? 600 : 150))));
    const up = () => { el.removeEventListener('pointermove', move); el.removeEventListener('pointerup', up); el.removeEventListener('pointercancel', up); };
    el.addEventListener('pointermove', move); el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up);
  };
  const [view, setViewState] = useState(lastWaveView);
  const setView = (v: number) => { lastWaveView = v; setViewState(v); };
  const shown = usesTable ? view : 0;
  // SUSTRACTIVA's wavetable wave reads frame 0 of a single-frame table (no morph to the next).
  const position = type === 2 || frames > 1 ? morph : 0;
  const fx = type === 2;
  const preview = usePreview(usesTable ? {
    index: table, position, spec: fx ? spec : 0, specAmt, dist: fx ? dist : 0, distAmt, distPhase, stack: shown === 1 ? 24 : 0,
  } : null);
  const pts = preview?.points;
  const path = useMemo(() => {
    if (type === 5 || type === 6) return '';                           // DX7 / MT-32: name only
    if (usesTable && !pts) return '';                                  // table not loaded yet: its name
    const ratio = Math.pow(2, semi / 12);
    const mixer = type === 0 && (wave === 8 || wave === 9 || wave === 31);
    const ys: number[] = [];
    let peak = 1e-3;
    for (let i = 0; i <= 160; i++) {
      const p = i / 80;                                                   // two cycles
      let y: number;
      if (usesTable) y = pts ? tableAt(pts, p) : 0;
      else if (mixer) {
        y = saw * (2 * frac(p) - 1) + (wave === 31 ? 0 : pulse * (frac(p) < pw ? 1 : -1))
          + sub * (wave === 31 ? 2 * frac(p / 2) - 1 : (frac(p / 2) < .5 ? 1 : -1)) + noise * Math.sin(p * 91.7) * Math.cos(p * 37.3)
          + osc2 * waveSample(osc2Wave === 1 ? 1 : osc2Wave === 2 ? 2 : 0, p * ratio, pw);
      } else y = waveSample(wave, p, pw);
      ys.push(y); peak = Math.max(peak, Math.abs(y));
    }
    return ys.map((y, i) => `${i ? 'L' : 'M'}${(i / 160) * W} ${H / 2 - (y / peak) * (H / 2 - 6)}`).join('');
  }, [type, wave, saw, pulse, sub, noise, pw, osc2, semi, osc2Wave, usesTable, pts]);
  const stack3d = useMemo(() => (shown === 1 && preview?.stack?.length && pts ? stackPaths(preview.stack, pts, frames > 1 || type === 2 ? position : 0) : null),
    [shown, preview, pts, position, frames, type]);
  const bars = useMemo(() => (shown === 2 && preview?.harmonics?.length ? spectrumPath(preview.harmonics) : ''), [shown, preview]);
  const info = usesTable ? `${type === 0 ? 'WT · ' : ''}${tables[table]?.name ?? ''}${frames > 1 || type === 2 ? ` · ${Math.round(morph * 100)}%` : ''}`
    : type === 0 ? SYNTH_WAVES[wave] : SYNTH_SYNTHESIS_TYPES[type];
  const draggable = type === 2;
  const title = shown === 1 ? 'OSC · 3D' : shown === 2 ? 'OSC · ARMÓNICOS' : 'OSC';
  const ready = shown === 0 ? !!path : shown === 1 ? !!stack3d : !!bars;
  return (
    <Screen title={title} info={info} message={ready ? undefined : info} className={`synth-screen--wave${usesTable ? ' has-views' : ''}${draggable ? ' is-draggable' : ''}`} axis={shown === 0}
      onPointerDown={draggable ? dragPosition : undefined} hint={draggable ? 'Arrastra en vertical para mover la POSICIÓN (Mayús: ajuste fino)' : undefined}
      controls={usesTable ? (
        <div className="synth-screen__views" role="group" aria-label="Vista de la wavetable">
          {WAVE_VIEWS.map((v, i) => (
            <button key={v} type="button" className={i === shown ? 'is-on' : ''} aria-pressed={i === shown} onClick={() => setView(i)}
              title={['Un ciclo, como suena (morph y distorsión incluidos)', 'Todos los fotogramas de la tabla; el actual iluminado', 'Armónicos 1–64 del ciclo actual (dB)'][i]}>{v}</button>
          ))}
        </div>) : undefined}>
      {shown === 0 && path && <path className="synth-screen__line" d={path} />}
      {stack3d && <>
        {stack3d.back.map((c, i) => <path key={i} className="synth-screen__frame" d={c.d} style={{ opacity: c.o }} />)}
        <path className="synth-screen__line" d={stack3d.front} />
      </>}
      {bars && <path className="synth-screen__bars" d={bars} />}
    </Screen>
  );
}

// ---------------------------------------------------------------- filter
function filterMag(type: number, x: number, q: number): number {
  const d = (qq: number) => Math.sqrt((1 - x * x) ** 2 + (x / qq) ** 2);
  switch (type) {
    case 1: return (x * x) / d(q);                                       // HP12
    case 2: return (x / q) / d(q);                                       // BP12
    case 3: return Math.abs(1 - x * x) / d(q);                           // notch
    case 4: case 5: return (1 / d(.5 + q * .55)) * (1 / d(.54));         // 24 dB LP (ladder / OTA)
    default: return 1 / d(q);                                            // LP12
  }
}

/** Filter response at the knob cutoff, with the envelope's reach dotted. */
export function FilterScreen({ L }: { L: string }) {
  const type = Math.round(pv(`${L}filtType`, 5));
  const cut = pv(`${L}cut`, 2000), q = pv(`${L}res`, .8), env = pv(`${L}filtEnv`, 0);
  const curve = (fc: number) => {
    const pts: string[] = [];
    for (let i = 0; i <= 120; i++) {
      const f = 20 * Math.pow(1000, i / 120);
      const db = 20 * Math.log10(Math.max(filterMag(type, f / fc, Math.max(q, .5)), 1e-4));
      const y = 4 + ((18 - Math.max(-36, Math.min(18, db))) / 54) * (H - 6);   // +18 dB top, -36 dB bottom
      pts.push(`${i ? 'L' : 'M'}${(i / 120) * W} ${y}`);
    }
    return pts.join('');
  };
  const main = curve(cut);
  const reach = Math.abs(env) > .02 ? curve(Math.min(20000, Math.max(20, cut * Math.pow(2, env * 5)))) : '';
  const fmt = cut >= 1000 ? `${(cut / 1000).toFixed(cut >= 10000 ? 0 : 1)}k` : `${Math.round(cut)}`;
  return (
    <Screen title="FILTER" info={`${SYNTH_FILTER_TYPES[type] ?? ''} · ${fmt} Hz`} className="synth-screen--filter">
      {reach && <path className="synth-screen__ghost" d={reach} />}
      <path className="synth-screen__fill" d={`${main}L${W} ${H}L0 ${H}Z`} />
      <path className="synth-screen__line" d={main} />
    </Screen>
  );
}

// ---------------------------------------------------------------- LFO
export function LfoScreen({ n }: { n: number }) {
  const P = `L${n}_`;
  const on = pv(`${P}lfoEnabled`, 0) >= .5;
  const wave = Math.round(pv(`${P}lfoWave`, 0)), rate = pv(`${P}lfoRate`, 2), depth = pv(`${P}lfoDepth`, .5);
  const delay = pv(`${P}lfoDelay`, 0), fade = pv(`${P}lfoFade`, 0);
  const path = useMemo(() => {
    const seconds = 2, pts: string[] = [];
    let held = 0;
    for (let i = 0; i <= 200; i++) {
      const t = (i / 200) * seconds, p = t * Math.min(rate, 6);
      let v: number;
      switch (wave) {
        case 1: v = 1 - 4 * Math.abs(frac(p) - .5); break;
        case 2: v = 2 * frac(p) - 1; break;
        case 3: v = frac(p) < .5 ? 1 : -1; break;
        case 4: if (i === 0 || Math.floor(p) !== Math.floor(p - Math.min(rate, 6) * seconds / 200)) held = Math.sin(Math.floor(p) * 12.9898) * 2 % 1; v = held; break;
        case 5: v = Math.sin(p * 2.1) * .6 + Math.sin(p * 5.3) * .4; break;
        default: v = Math.sin(2 * Math.PI * p);
      }
      const gain = t < delay ? 0 : fade > 0 ? Math.min(1, (t - delay) / fade) : 1;
      pts.push(`${i ? 'L' : 'M'}${(i / 200) * W} ${H / 2 - v * gain * Math.max(.08, depth) * (H / 2 - 5)}`);
    }
    return pts.join('');
  }, [wave, rate, depth, delay, fade]);
  return (
    <Screen title={`LFO ${'ABCD'[n - 1]}`} info={on ? `${SYNTH_LFO_WAVES[wave]} · ${rate.toFixed(2)} Hz` : 'OFF'} className={`synth-screen--lfo${on ? '' : ' is-off'}`}>
      <path className="synth-screen__line" d={path} />
    </Screen>
  );
}
