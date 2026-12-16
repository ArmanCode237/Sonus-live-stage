// One component per module: the provider hooks (and their engine requests) only run while
// the browser is open.
import { SoundBrowser } from './SoundBrowser';
import { useOrganSources, usePianoSources, useSynthSources } from './providers';

// v46: only synth patches (factory, edited, user). DX7 voices, MT-32 timbres and D-50 patches
// are browsed in their engine (SYNTH → FUENTE of a DX7 / LA · MT-32 layer).
export function SynthSoundBrowser({ layer = 0, onClose, inline }: { layer?: number; onClose: () => void; inline?: boolean }) {
  return <SoundBrowser module="synth" title="SYNTH · BROWSER" provider={useSynthSources()} layer={layer} onClose={onClose} inline={inline} />;
}

export function OrganSoundBrowser({ onClose, inline }: { onClose: () => void; inline?: boolean }) {
  return <SoundBrowser module="organ" title="ORGAN · BROWSER" provider={useOrganSources()} onClose={onClose} inline={inline} />;
}

export function PianoSoundBrowser({ layer, onClose, inline }: { layer: number; onClose: () => void; inline?: boolean }) {
  return <SoundBrowser module="piano" title={inline ? 'PIANO · BROWSER' : `PIANO · BROWSER · CAPA L${layer + 1}`} provider={usePianoSources(layer)} layer={layer} onClose={onClose} inline={inline} />;
}
