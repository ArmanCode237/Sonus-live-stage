// v54 start-up: the native window (src/app/NativeWindow.cpp) stays invisible behind the
// start-up splash until the console has painted. We tell it once the first engine state
// has been rendered (two animation frames after it arrives) and the fonts are ready, or
// after a few seconds whatever happens. In a browser there is no binding: nothing to do.
import { engine } from './engine';

type ReadyFn = () => Promise<unknown>;

export function signalNativeReadyWhenPainted(maxWaitMs = 6000): void {
  const ready = (window as unknown as { __liveStageReady?: ReadyFn }).__liveStageReady;
  if (typeof ready !== 'function') return;
  let sent = false;
  const send = () => {
    if (sent) return;
    sent = true;
    unsubscribe();
    clearTimeout(timer);
    void ready().catch(() => undefined);
  };
  const afterPaint = () => {
    const fonts = (document as Document & { fonts?: FontFaceSet }).fonts;
    const fontsReady = fonts ? Promise.race([fonts.ready, new Promise(r => setTimeout(r, 800))]) : Promise.resolve();
    void fontsReady.then(() => requestAnimationFrame(() => requestAnimationFrame(send)));
  };
  let waiting = false;
  const check = () => {
    if (waiting || !engine.state || engine.connection !== 'online') return;
    waiting = true;
    afterPaint();
  };
  const unsubscribe = engine.subscribe(check);
  const timer = setTimeout(send, maxWaitMs);
  check();
}
