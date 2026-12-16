# VALIDATION REPORT — refactor 1.2.1, bloque 1 (PANIC, recuperación, teclado virtual)

Fecha: 2026-12-14.

## Entorno probado

- **Sistema:** Windows 10 Pro 19045.
- **Ejecutable:** standalone `SonusLiveStage.exe --headless` (MinGW, build local), FULL.
- **Navegador:** Google Chrome (playwright-core) contra `http://127.0.0.1:8080`.
- **Datos:** copia de prueba en una carpeta temporal (`LOCALAPPDATA` apuntando a un scratch). No se usaron datos reales del usuario.

## No probado

- WebView2 (ventana de la app), WKWebView y macOS.
- Plug-in VST3 / AU y ningún DAW.
- Edición DEMO.
- Dispositivos MIDI físicos y mapeos MIDI / OSC reales de PANIC: el parámetro `panic` comparte la función `StageApp::panic()` con HTTP y WebSocket, pero no se disparó desde un controlador.
- Carga en frío de samples de piano: las cargas concurrentes fueron presets del synth y cambios de programa.

## Resultados

### Pruebas automáticas

| Suite | Resultado |
|---|---|
| C++ `ctest` (build-tests, 35 pruebas, incluidas live_safety_v324, live_clickfree_v32, param_reader_v31, control_mappings_v31, midi_learn_reserved_v31, insert_chain_v31, bus_fx_v36) | 35 / 35 |
| webui `tsc --noEmit` | sin errores |
| webui `vitest` | 60 / 60 (12 nuevas: `keyHolds`, `panic`; 3 nuevas: `virtualNotes`) |
| webui `npm run build` | OK; `ui/app` regenerado |

### PANIC (medido)

Medido con `/api/panic` sobre HTTP en loopback. «Procesado» es el tiempo hasta que `/api/state` informa un nuevo `panic.processed`.

| Escenario | Aceptado (respuesta HTTP) | Procesado, confirmado por el hilo de audio |
|---|---|---|
| Reposo, 10 PANIC | mediana 0,4 ms, máx. 0,8 ms | 10 / 10, mediana 4,6 ms, máx. 7,1 ms |
| Durante 185 cargas concurrentes (presets del synth + recall de programas), 15 PANIC | mediana 0,4 ms, máx. 10,9 ms | 15 / 15, mediana 43,6 ms, máx. 52,2 ms |

- **Bajo carga, el tiempo de «procesado» incluye la espera de `/api/state`.** Esa ruta toma el mismo `dataMutex` que las cargas; PANIC no lo toma. Es una cota superior del método de medida, no la latencia de PANIC.
- **Las cargas concurrentes no fallaron:** 0 errores, mediana 47 ms.
- **Desde la interfaz (Chrome):** el botón pasa por `sent → processed` y muestra «PANIC: notas apagadas».
- **Con un diálogo modal abierto** (RECUPERAR SESIÓN): el PANIC del diálogo coincide con el de la cabecera (diferencia < 0,2 px a zoom 90 %). Un clic se procesó (`processed` 31 → 32) y el diálogo siguió abierto.

### Recuperación de sesión (standalone)

Escenarios ejecutados sobre los archivos reales de `session/`. El «cierre limpio» se simuló borrando `running.lock`, que es lo que hace la app al salir.

| # | Escenario | Resultado |
|---|---|---|
| 1 | Cierre inesperado → arranque | se ofrece; `autosave.json` → `recovery.json` |
| 2 | «Más tarde» + cierre limpio → arranque | se sigue ofreciendo (antes: inaccesible) |
| 3 | Segundo cierre inesperado con uno pendiente | el anterior va a `recovery-archive/recovery-…json`; el nuevo queda pendiente |
| 4 | Restaurar | aplicado; el archivo se archiva, no se borra |
| 5 | Descartar | `recovery.json` borrado, estado limpio |
| UI | × del diálogo | no llama al motor; aparece el aviso RECUPERAR; el motor sigue ofreciéndola; el aviso reabre el diálogo |

### Teclado virtual

- **Pruebas unitarias (`KeyHolds`):** un puntero, dos dedos en la misma tecla, acorde multitouch, deslizar a otra tecla, `leave` de otra tecla, `releaseAll` idempotente y eventos `up` duplicados.
- **REST:** con respuestas desordenadas a propósito, el motor recibe `on, off, on, off` en orden. Un *note off* perdido sin conexión se reenvía al volver, salvo que la tecla esté pulsada de nuevo.
- **En Chrome:** con una tecla mantenida, ocultar el teclado deja `activeKeys` en 0.
