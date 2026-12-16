# Validación visual — rediseño v41 (etapa 1)

Fecha: 2026-12-14. Cambios: [CHANGELOG_UI.md](CHANGELOG_UI.md). Sistema visual: [DESIGN_SYSTEM.md](DESIGN_SYSTEM.md).

## Entorno

- **App:** `SonusLiveStage.exe --headless` (build local), sirviendo `ui/app` en `http://127.0.0.1:8080`.
- **Datos:** una carpeta `LOCALAPPDATA` temporal de pruebas, nunca los datos reales del usuario.
  - El motor abre el dispositivo de audio configurado en esos datos (ASIO).
  - El MIDI de entrada es el real del equipo.
- **Navegador:** Chrome de escritorio sin interfaz, mediante playwright-core. Zoom de la app: AUTO (fallback CSS).
- **No probado en esta etapa:**
  - WebView2 del .exe con ventana;
  - plugin VST3 / AU en un DAW;
  - macOS;
  - pantallas táctiles reales;
  - lectores de pantalla.

## Comandos ejecutados (en `webui/`)

| Comando | Resultado |
|---|---|
| `npm run typecheck` | OK |
| `npm test` | 14 archivos, **64 / 64** pruebas |
| `npm run build` | OK (regenera `ui/app/`) |
| `npm ci` | **No ejecutado.** Borra y reinstala `node_modules` desde la red; no se arriesgó el entorno de trabajo |
| `node scripts/layout-audit.mjs http://127.0.0.1:8080 --sizes 960x600,1024x768,1280x720,1366x768,1440x900,1920x1080,2560x1440,3440x1440 --themes stage,studio` | **544 / 544** comprobaciones |

La auditoría recorre 8 rutas × 8 tamaños × 2 temas, con el teclado virtual oculto. Comprueba:
- scroll del documento;
- controles recortados sin scroll que los alcance;
- enlaces de navegación visibles;
- diálogos por encima de todo: navegador de instrumentos y diálogo STORE, desde PERFORM.

## Pruebas funcionales de la capa visual

| Prueba | Resultado |
|---|---|
| Escribir `50` en el volumen MASTER de la cabecera (mostraba `100`) | Motor `volume`: 1,5 → **0,75**; lectura `50`; valor original restaurado |
| Escribir `50` en el volumen del SYNTH (mostraba `55`) | `synthMasterVol`: 0,82 → **0,75**; lectura `50`; restaurado |
| Formato y entrada de todos los IDs de volumen, dB y niveles no-volumen | Pruebas unitarias en `params/spec.entry.test.ts` |
| Densidad para 960×600 … 3440×1440 | Pruebas unitarias en `store/density.test.ts`; a 2560×1440 se ve EXPANDED |
| PERFORM con teclado virtual visible a 960×600 y 1280×720 | Todo visible, sin scroll global (capturas `*-kb`) |

## Capturas

- Antes: [ui-redesign/before/](ui-redesign/before/)
- Después: [ui-redesign/after/](ui-redesign/after/)
- Contenido:
  - las 8 rutas a 1280×720, 960×600 y 1920×1080 (tema Stage);
  - PERFORM y SYNTH con teclado en Studio Dark (1280×720);
  - PERFORM con teclado a 960×600;
  - PERFORM y ORGAN a 2560×1440 (solo en "después").
- Formato: JPEG de calidad 86, para no pesar en el repositorio.

## Problemas funcionales encontrados (documentados, no corregidos)

1. **El doble clic en un knob de volumen lo deja en 0.**
   - El valor "por defecto" de cualquier parámetro es el mínimo de su rango, porque el catálogo del motor no publica valores por defecto (`makeSpec`). Pasa igual con POR DEFECTO del menú contextual (CUTOFF → 40 Hz).
   - Con los volúmenes ahora en las cabeceras de PERFORM, un doble clic accidental silencia el módulo.
   - Propuesta para una etapa funcional: valores por defecto publicados por el motor, o confirmación para los volúmenes.
2. **Las flechas no siempre cambian la lectura 0–100.**
   - El paso de teclado y rueda de un volumen sigue siendo 0,01 en el valor real, es decir, 0,67 en la escala 0–100. Una pulsación de flecha a veces no cambia la lectura entera.
   - Se conservó a propósito (sensibilidad sin cambios).
   - Propuesta: un paso propio de 1/100 del rango para los volúmenes.
3. **La ganancia unidad se lee como 67.**
   - Los volúmenes tienen rango real 0–1,5, así que 1,0 (ganancia unidad) se ve como **67** y 100 es +3,5 dB.
   - Es la correspondencia real pedida, pero conviene decidir si marcar visualmente la ganancia unidad, por ejemplo con una muesca en el knob.
4. **`layout-audit.mjs` estaba desactualizado.**
   - Seguía esperando `.status--offline`, que ya no existe, y se bloqueaba con el diálogo de recuperación de sesión del bloque 1.
   - Corregido en la herramienta, no en la app: ahora pulsa MÁS TARDE.

## Riesgos y límites de esta validación

- La auditoría comprueba la geometría, no la estética. Las capturas se revisaron a mano solo en una parte de las combinaciones: PERFORM en todos los tamaños, y el resto de páginas a 1280×720 y 2560×1440.
- No se probó el modo plugin. La densidad COMPACT está pensada para él, pero no se ha verificado dentro de un DAW.

## SYNTH — rediseño avanzado (v41)

**Comandos (en `webui/`):**
- `npm run typecheck`: OK.
- `npm test`: 14 archivos, 64 / 64 pruebas.
- `npm run build`: OK, assets en `ui/app/`.
- `layout-audit.mjs` (todas las rutas, temas Stage y Studio Dark): 272 / 272.

**Capturas:**
- Antes: [ui-redesign/synth-before/](ui-redesign/synth-before/). Después: [ui-redesign/synth-after/](ui-redesign/synth-after/).
- Capas A–D con los cuatro motores: SUSTRACTIVA, WAVETABLE, DX7 y MT-32 sin ROMs.
- Tamaños:
  - Stage a 960×600, 1280×720, 1920×1080 y 2560×1440;
  - Studio Dark a 960×600 y 1280×720.
- Las 8 pestañas del deck de las capas A y B a 1280×720, en ambos temas.
- PIANO, ORGAN, PERFORM y FX a 1280×720 revisados: sin cambios visuales.

**Estado de prueba:**
- Las capas B–D se configuraron con WAVETABLE / DX7 / MT-32 y se activaron en un perfil scratch (`LOCALAPPDATA` temporal).
- Después se restauraron a SUSTRACTIVA y apagadas.
- No se usaron datos del usuario.

**Límites:**
- La revisión fue visual: no se probó el arrastre de fuentes de modulación con ratón real, solo que los chips conservan los mismos atributos y manejadores.
- Las ROMs del MT-32 no están instaladas, así que el editor MT-32 se vio solo en su estado "sin ROMs".
- No se probó dentro de un DAW (modo plugin).
