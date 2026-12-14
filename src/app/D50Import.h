#pragma once
// Roland D-50 patch banks (sysex DT1 dumps, e.g. the user's PN-D50-00 card) on the
// Live Stage LA · MT-32 engine (v38): each D-50 tone becomes the editable MT-32 timbre of
// one layer. The D-50 and the MT-32 share the LA32 partial (WG / TVF / TVA with the same
// parameter ranges and the same 7 partial-pair structures), so synth partials translate
// directly. PCM partials need the D-50 wave ROM, which the MT-32 does not have: they are
// played as synth partials (one-shot attacks as short percussive partials). Without the
// user's MT-32 ROMs the MT-32 engine is silent (the UI warns).
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace D50 {

constexpr int PATCH_BYTES = 448;              // 2 tones x (2 partials + common) + patch block
using Patch = std::array<uint8_t, PATCH_BYTES>;

/** Parses a D-50 bulk dump (Roland DT1 messages, model 0x14) into its 64 patches. */
bool parseBank(const std::vector<uint8_t>& sysex, std::vector<Patch>& patches, std::string& error);
/** Patch name and the names of its upper / lower tones (D-50 character set). */
std::string patchName(const Patch& p);
std::string upperToneName(const Patch& p);
std::string lowerToneName(const Patch& p);
/** Key mode name: WHOLE, DUAL, SPLIT, SEPARATE, ... */
std::string keyModeName(const Patch& p);
/** Synth module parameters (the factory-preset JSON schema) approximating the patch. */
nlohmann::json toSynthParams(const Patch& p);

} // namespace D50
