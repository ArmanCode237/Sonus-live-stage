// Master section: module mix, master output and keyboard performance controls.
// v41: MASTER volume lives in the panel header (like PIANO / SYNTH / ORGAN volumes in theirs);
// the three module strips show the module ON key and its real output meter (dBFS).
import { KEYBOARD_TOUCH } from '../../data/constants';
import { useEngine, useParam } from '../../store/hooks';
import { ParamKnob } from '../../ui/Knob';
import { LevelMeter } from '../../ui/LevelMeter';
import { Meter, Panel, ParamLedChoice, ParamToggle } from '../../ui/controls';
import { useMapAttrs } from '../../store/mappings';
import { HeadVolume } from './HeadVolume';

/** v46 hardware rocker: − key · LCD window (value + unit, position bar) · + key.
 *  Double-click the window to return to 0. */
function Stepper({ id, label, min, max, unit }: { id: string; label: string; min: number; max: number; unit: string }) {
  const { value, set } = useParam(id);
  const mapAttrs = useMapAttrs(id);
  const v = Math.round(value ?? 0);
  const pos = max > min ? (v - min) / (max - min) : 0.5;
  return (
    <div className={`stepper stepper--v46${v !== 0 ? ' is-shifted' : ''}`} role="group" aria-label={label} {...mapAttrs}>
      <span className="stepper__label">{label}</span>
      <div className="stepper__controls stepper__rocker">
        <button type="button" className="stepper__key stepper__key--down" aria-label={`${label} −`} disabled={v <= min} onClick={() => set(v - 1)}>
          <span aria-hidden="true">−</span></button>
        <output className={`stepper__value${v !== 0 ? ' is-shifted' : ''}`} title="Doble clic: volver a 0" onDoubleClick={() => set(0)}>
          <span className="stepper__num">{v > 0 ? `+${v}` : v}</span><span className="stepper__unit">{unit}</span>
          <span className="stepper__pos" aria-hidden="true"><i style={{ left: `${pos * 100}%` }} /></span>
        </output>
        <button type="button" className="stepper__key stepper__key--up" aria-label={`${label} +`} disabled={v >= max} onClick={() => set(v + 1)}>
          <span aria-hidden="true">+</span></button>
      </div>
    </div>
  );
}

/** v46 module power key: the module colour, an LED strip and its ON / OFF state. */
function ModuleKey({ id, name, tone }: { id: string; name: string; tone: string }) {
  const { value, set } = useParam(id);
  const mapAttrs = useMapAttrs(id);
  const on = (value ?? 0) >= 0.5;
  return (
    <button type="button" className={`module-key module-key--${tone}${on ? ' is-on' : ''}`} aria-pressed={on}
      aria-label={`${name}: ${on ? 'encendido' : 'apagado'}`} title={`${name}: ${on ? 'encendido' : 'apagado'} (clic derecho para mapear MIDI / OSC)`}
      onClick={() => set(on ? 0 : 1)} {...mapAttrs}>
      <span className="module-key__led" aria-hidden="true" />
      <span className="module-key__name">{name}</span>
      <span className="module-key__state">{on ? 'ON' : 'OFF'}</span>
    </button>
  );
}

const MODULES = [['PIANO', 'pianoEnabled', 0, 'piano'], ['SYNTH', 'synthEnabled', 1, 'synth'], ['ORGAN', 'organEnabled', 2, 'organ']] as const;

function ModuleMeter({ index, name }: { index: number; name: string }) {
  const peak = useEngine(s => (s as { modulePeaks?: number[] } | undefined)?.modulePeaks?.[index] ?? 0);
  return <LevelMeter value={peak} vertical compact title={`${name}: pico de salida del módulo (dBFS, referencia visual)`} />;
}

export function MasterSection() {
  const peakL = useEngine(s => s?.peakL ?? 0);
  const peakR = useEngine(s => s?.peakR ?? 0);
  const clip = useEngine(s => s?.clipping ?? false);
  return (
    <Panel title="MASTER" variant="chassis" className="master"
      actions={<><Meter left={peakL} right={peakR} clip={clip} /><HeadVolume id="volume" label="MASTER" /></>}>
      <div className="mix">
        {MODULES.map(([name, power, index, tone]) => (
          <div key={name} className="mix__strip mix__strip--module">
            <ModuleKey id={power} name={name} tone={tone} />
            <ModuleMeter index={index} name={name} />
          </div>
        ))}
        <div className="mix__strip mix__strip--master">
          <span className="mix__strip-title">OUTPUT</span>
          <div className="row"><ParamKnob id="pan" label="PAN" size="sm" /><ParamKnob id="tune" label="TUNE" size="sm" /></div>
        </div>
      </div>
      <div className="master__perf">
        <Stepper id="transpose" label="TRANSPOSE" min={-12} max={12} unit="ST" />
        <Stepper id="octave" label="OCTAVE SHIFT" min={-2} max={2} unit="OCT" />
        <div className="master__touch"><ParamLedChoice id="touch" label="KB TOUCH" options={KEYBOARD_TOUCH} /></div>
        <div className="master__softrel"><ParamToggle id="softRelease" label="SOFT REL" small /></div>
      </div>
    </Panel>
  );
}
