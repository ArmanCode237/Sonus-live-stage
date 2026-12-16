// v41 adaptive density (presentation only). The console canvas size — in CSS px, after the
// existing zoom / AUTO scaling — picks one of three densities, published as <html data-density>:
//   compact   small windows and plugin editors (narrower than 1180 or lower than 700)
//   standard  conventional desktop
//   expanded  large screens (from 1800 × 1000)
// CSS tokens (rail width, bar heights, type sizes) follow it; controls keep their behaviour.
import { useSyncExternalStore } from 'react';

export type Density = 'compact' | 'standard' | 'expanded';
export const DENSITY_LABEL: Record<Density, string> = { compact: 'COMPACT', standard: 'STANDARD', expanded: 'EXPANDED' };

export function densityFor(width: number, height: number): Density {
  if (width < 1180 || height < 700) return 'compact';
  if (width >= 1800 && height >= 1000) return 'expanded';
  return 'standard';
}

let current: Density = 'standard';
const listeners = new Set<() => void>();
function publish(next: Density) {
  if (next === current && document.documentElement.dataset.density === next) return;
  current = next;
  document.documentElement.dataset.density = next;
  listeners.forEach(l => l());
}

/** Follows the size of `el` (the console). Returns the cleanup. */
export function watchDensity(el: HTMLElement): () => void {
  const update = () => publish(densityFor(el.offsetWidth, el.offsetHeight));
  update();
  const ro = new ResizeObserver(update);
  ro.observe(el);
  return () => ro.disconnect();
}

export function useDensity(): Density {
  return useSyncExternalStore(l => { listeners.add(l); return () => listeners.delete(l); }, () => current, () => current);
}
