# PicoFaceD5 en Live Stage

Motor D-50 de [PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection) (Michi71),
**GPL-3.0-or-later** (`LICENSE`), tomado de la copia del proyecto fm1-d50 (`README.md` de esta carpeta, que
describe sus cambios: `D5_REVERB_*`, `Patch::attach_reverb`, el orden de key modes del firmware v1.06, etc.).
Live Stage es AGPL-3.0; la GPL-3.0 y la AGPL-3.0 se pueden combinar (sección 13 de ambas). Conserva estos avisos.

Qué se usa aquí:
- `include/d5_engine/*.h`: sin cambios respecto de fm1-d50.
- `include/d5_pcm_table.h`: generado desde `tools/d5_sample_table.json` (la tabla congelada de PicoFaceD5: offsets,
  longitudes y bucles dentro del espacio PCM decodificado; no contiene datos de Roland). Normalmente lo escribe
  `d5_make_blob.py` junto con el blob PCM; aquí solo se generó la tabla, porque el PCM se decodifica en tiempo de
  ejecución desde las ROMs del usuario (`src/dsp/D50Engine.cpp`).
- No se incluyen `d5_presets.h` ni las herramientas Python.

**No hay datos de Roland en este repositorio.** Las parciales sintéticas (cuadrada / sierra, TVF, TVA, estructuras,
ring mod, chorus, EQ y reverb) suenan sin ROM. Las parciales PCM necesitan las ROMs de ondas del D-50 del usuario
(IC30 + IC29, o la combinada IC30 de placas tardías) en `roms/d50/`; se identifican por CRC32, como en `d5_rom.py`.

**v47 (envoltorio, `src/dsp/D50Engine.cpp`; el motor no cambia):** remuestreo 32 kHz → tarjeta con sinc Kaiser de 32
coeficientes (beta 8, corte 15 kHz) en lugar de Hermite + paso bajo de 14 kHz; pitch bend con el rango del patch (pb[26]),
aftertouch y Hold Mode del patch (pb[21]) en SPLIT / SEPARATE, como el envoltorio de fm1-d50.
