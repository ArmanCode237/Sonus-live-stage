#pragma once
// v37: import of Vital wavetables (.vitaltable, JSON). Vital tables have up to 257 frame
// positions of 2048 samples built from "sources" (Wave Source, Line Source, Audio File
// Source) and optional modifiers. Here the sources are rendered as Vital does and the
// result is resampled to the synth's table (SYNTH_WAVETABLE_SIZE samples, up to
// SYNTH_WT_MAX_FRAMES frames scanned by WT MORPH). Modifiers are reported, not applied.
#include "../modules/StageSynthModule.h"
#include <string>
#include <vector>

namespace SonusDSP {

struct VitalTableImport {
    bool ok = false;
    std::string error;                     // why it could not be imported (Spanish, for the UI)
    std::vector<std::string> warnings;     // parts rendered approximately or skipped
    Wavetable table;                       // frames filled, mips not built yet
    int vitalKeyframes = 0;                // keyframes found in the file
};

/** Parses a .vitaltable document. `fallbackName` is used when the file has no "name". */
VitalTableImport importVitalTable(const std::string& text, const std::string& fallbackName);

/** v38: parses a Surge wavetable (.wt, binary "vawt"). Keeps up to `maxFrames` waves. */
VitalTableImport importSurgeWavetable(const std::string& bytes, const std::string& name, int maxFrames = SYNTH_WT_MAX_FRAMES);

} // namespace SonusDSP
