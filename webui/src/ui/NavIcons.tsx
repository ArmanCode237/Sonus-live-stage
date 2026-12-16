// v41 navigation icons: one stroke family (20 × 20 grid, 1.6 px stroke, round joins),
// drawn for Sonus Live Stage. They inherit the text colour (currentColor).
import type { ReactElement } from 'react';

export type NavIconName = 'perform' | 'piano' | 'synth' | 'organ' | 'fx' | 'zones' | 'library' | 'settings';

const PATHS: Record<NavIconName, ReactElement> = {
  // Program display above two rows of pads.
  perform: <><rect x="2.5" y="3" width="15" height="5" rx="1.2" /><rect x="2.5" y="11" width="4" height="3" rx=".8" /><rect x="8" y="11" width="4" height="3" rx=".8" /><rect x="13.5" y="11" width="4" height="3" rx=".8" /><path d="M2.5 16.8h15" /></>,
  // Keyboard: white keys with three black keys.
  piano: <><rect x="2.5" y="3.5" width="15" height="13" rx="1.2" /><path d="M7.5 16.5v-4M12.5 16.5v-4" /><path d="M6 3.5v6.5h3V3.5M11 3.5v6.5h3V3.5" /></>,
  // Saw + sine: an oscillator.
  synth: <><path d="M2.5 13.5 7 6.5v7l4.5-7v7" /><path d="M12.5 10c1-3 2-3 2.5 0s1.5 3 2.5 0" /></>,
  // Drawbars at different heights.
  organ: <><path d="M4 3v8M8 3v13M12 3v5M16 3v10" /><path d="M2.8 11h2.4M6.8 16h2.4M10.8 8h2.4M14.8 13h2.4" /></>,
  // Mixer: three channel faders.
  fx: <><path d="M5 3v14M10 3v14M15 3v14" /><rect x="3.3" y="11" width="3.4" height="2.6" rx=".7" /><rect x="8.3" y="5.5" width="3.4" height="2.6" rx=".7" /><rect x="13.3" y="9" width="3.4" height="2.6" rx=".7" /></>,
  // Split keyboard: two ranges over a key strip.
  zones: <><path d="M2.5 5.5h7M12 5.5h5.5" /><path d="M2.5 4v3M9.5 4v3M12 4v3M17.5 4v3" /><rect x="2.5" y="10" width="15" height="6.5" rx="1" /><path d="M6 10v6.5M10 10v6.5M14 10v6.5" /></>,
  // Stacked cartridges / sound banks.
  library: <><rect x="3" y="3" width="3.2" height="14" rx=".8" /><rect x="7.6" y="3" width="3.2" height="14" rx=".8" /><path d="m12.6 4.2 3-1 3.2 12.8-3 .9z" /></>,
  // Gear.
  settings: <><circle cx="10" cy="10" r="2.6" /><path d="M10 2.5v2.2M10 15.3v2.2M2.5 10h2.2M15.3 10h2.2M4.7 4.7l1.6 1.6M13.7 13.7l1.6 1.6M4.7 15.3l1.6-1.6M13.7 6.3l1.6-1.6" /><circle cx="10" cy="10" r="5.4" /></>,
};

export function NavIcon({ name, size = 20 }: { name: NavIconName; size?: number }) {
  return (
    <svg className="nav-icon" width={size} height={size} viewBox="0 0 20 20" fill="none" stroke="currentColor"
      strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true" focusable="false">
      {PATHS[name]}
    </svg>
  );
}
