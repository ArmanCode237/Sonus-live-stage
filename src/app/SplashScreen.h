#pragma once
// v54 start-up window: a small native splash shown from the first instant of the standalone
// app (Windows native-window builds), while the engine loads ROMs, samples and devices and
// while WebView2 loads the console. It shows the boot steps as they happen and closes when the
// console has painted (NativeWindow reveals the main window then). Elsewhere: no-ops.
namespace splash {

/** Opens the splash on its own thread (its own message loop: it keeps animating while the
 *  main thread is busy). Idempotent. */
void show();
/** Latest boot step (bootStep calls it); any thread. */
void status(const char* message);
/** Closes it and waits for its thread. Idempotent; safe if it never opened. */
void close();
/** True while the splash is on screen. */
bool visible();

} // namespace splash
