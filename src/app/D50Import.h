#pragma once
// Roland D-50 patch banks (sysex DT1 dumps, e.g. the user's PN-D50-00 card) on the
// Live Stage LA · MT-32 engine (v38): each D-50 tone becomes the editable MT-32 timbre of
// one layer (v38). v45: toNativeParams plays the patch natively instead. The D-50 and the MT-32 share the LA32 partial (WG / TVF / TVA with the same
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
/** v47: Roland DT1 bulk dump of up to 64 patches (device 00, 256 data bytes a message, from
 *  address 02 00 00), the same format the D-50 sends and parseBank reads. */
std::vector<uint8_t> writeBank(const std::vector<Patch>& patches);
/** v47: INIT patch for creating a sound from scratch: WHOLE, one tone of two sawtooth partials
 *  (structure S + S, filter open, organ envelope), no effects but a little Small Hall. */
Patch initPatch();
/** v47: writes `name` (patch name, 18 characters, D-50 character set) into the patch. */
void setPatchName(Patch& p, const std::string& name);
/** v38: synth module parameters approximating the patch with editable MT-32 timbres. v47: no longer
 *  offered (one D-50 engine: toNativeParams); kept for tests/v38_mt32_timbre.cpp
 *  (one LA · MT-32 layer per tone; needs the MT-32 ROMs, PCM partials as synth partials). */
nlohmann::json toSynthParams(const Patch& p);
/** v45: the patch itself on one LA · MT-32 layer in native D-50 mode (PicoFaceD5): both
 *  tones, key mode, chorus, EQ and reverb as the D-50 plays them. Needs no ROM for synth
 *  partials; PCM partials need the user's D-50 wave ROMs. */
nlohmann::json toNativeParams(const Patch& p);

} // namespace D50
