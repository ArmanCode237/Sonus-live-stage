// v41 universal module header volume: the module's own volume knob, laid out in one row
// (label · knob · 0–100 readout) so it fits every panel header. Same ParamKnob, same parameter,
// same drag / wheel / keyboard / mapping behaviour as before; only its placement changed.
import { ParamKnob } from '../../ui/Knob';

export function HeadVolume({ id, label = 'VOL' }: { id: string; label?: string }) {
  return <div className="head-vol"><ParamKnob id={id} label={label} size="sm" /></div>;
}
