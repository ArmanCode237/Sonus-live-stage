// DX7 library: factory cartridges (presets/synth/dx7/factory, the Dexed banks) and
// user cartridges (<user data>/presets/dx7/user). A voice loaded into a synth layer
// turns that layer into a DX7 (synthesis type 5) played by msfa.
//   GET  /api/synth/dx7/banks                       -> cartridges with their 32 voice names
//   POST /api/synth/dx7/load   {layer, bank, voice} -> load a voice into a synth layer
//   POST /api/synth/dx7/import {name, hex}          -> store a .syx cartridge (hex bytes)
//   POST /api/synth/dx7/delete {bank}               -> remove a user cartridge
//   GET  /api/synth/mt32/status                     -> ROM status + the 128 timbre names
//   POST /api/synth/mt32/load  {layer, program}     -> MT-32 timbre on a synth layer
//   POST /api/synth/mt32/edit  {layer, set|hex|init|revert} -> v38 edited MT-32 timbre
//   GET  /api/synth/d50/banks                       -> D-50 patch banks found under roms/
//   POST /api/synth/d50/load   {bank, patch}        -> v47 D-50 patch, always native (PicoFaceD5) on layer A
//   POST /api/synth/d50/init                        -> v47 INIT patch (new D-50 sound from scratch) on layer A
//   POST /api/synth/d50/save   {layer, cartridge, slot, name} -> v47 the layer's patch into a user cartridge
//   POST /api/synth/d50/install {name, hex}         -> v47 a D-50 bank (.syx) as a new user cartridge
//                                                      (default, v45: PicoFaceD5 on layer 1) or "mt32" (v38:
//                                                      translated to editable MT-32 timbres, one layer per tone)
//   GET  /api/synth/d50/status                      -> D-50 wave ROM status (PCM partials)
//   POST /api/synth/d50/edit   {layer, set|hex}     -> v45 live edit of a layer's native D-50 patch bytes
//   GET  /api/synth/mod                             -> modulation matrix, sources, targets
//   POST /api/synth/mod        {connections:[...]}  -> replace the modulation matrix
#include "app/StageApp.h"
#include "app/UserDataPaths.h"
#include "dsp/Dx7Engine.h"
#include "dsp/Mt32Engine.h"
#include "dsp/D50Engine.h"
#include "app/D50Import.h"
#include "modules/SynthModMatrix.h"
#include <algorithm>
#include <map>
#include <set>
#include <fstream>
#include <iterator>

namespace {
fs::path dx7FactoryDir() { return fs::path(findUiDir()).parent_path() / "presets/synth/dx7/factory"; }
fs::path dx7UserDir() {
    const auto dir = stageUserDataDir() / "presets/dx7/user";
    std::error_code ec; fs::create_directories(dir, ec);
    return dir;
}

bool readCartridge(const fs::path& file, std::vector<SonusDSP::Dx7Voice>& voices, std::string& error) {
    std::ifstream in(file, std::ios::binary);
    if (!in) { error = "No se pudo abrir el cartucho"; return false; }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return SonusDSP::parseDx7Sysex(bytes, voices, error);
}

// "factory/SynprezFM_03" or "user/MyBank" -> file inside its own folder (no path escapes).
bool resolveBank(const std::string& id, fs::path& file) {
    const auto slash = id.find('/');
    if (slash == std::string::npos) return false;
    const std::string source = id.substr(0, slash), name = id.substr(slash + 1);
    if (name.empty() || name.find_first_of("/\\:") != std::string::npos || name.find("..") != std::string::npos) return false;
    if (source == "factory") file = dx7FactoryDir() / (name + ".syx");
    else if (source == "user") file = dx7UserDir() / (name + ".syx");
    else return false;
    return fs::is_regular_file(file);
}

json bankJson(const std::string& source, const fs::path& file) {
    std::vector<SonusDSP::Dx7Voice> voices; std::string error;
    if (!readCartridge(file, voices, error)) return json();
    json names = json::array();
    for (const auto& v : voices) names.push_back(SonusDSP::dx7VoiceName(v));
    const std::string name = file.stem().string();
    return {{"id", source + "/" + name}, {"name", name}, {"source", source}, {"voices", names}};
}

bool hexToBytes(const std::string& hex, std::vector<uint8_t>& out) {
    if (hex.size() % 2) return false;
    out.clear(); out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const auto byte = hex.substr(i, 2);
        if (!std::isxdigit(static_cast<unsigned char>(byte[0])) || !std::isxdigit(static_cast<unsigned char>(byte[1]))) return false;
        out.push_back(static_cast<uint8_t>(std::stoi(byte, nullptr, 16)));
    }
    return true;
}
// D-50 banks: any D-50 sysex dump under <project>/roms or <user data>/roms (subfolders too).
std::vector<std::pair<std::string, fs::path>> d50Roots() {
    return {{"project", fs::path(findUiDir()).parent_path() / "roms"}, {"user", stageUserDataDir() / "roms"}};
}
bool resolveD50(const std::string& id, fs::path& file) {
    const auto slash = id.find('/');
    if (slash == std::string::npos || id.find("..") != std::string::npos) return false;
    for (const auto& [key, root] : d50Roots()) {
        if (id.substr(0, slash) != key) continue;
        file = root / fs::path(id.substr(slash + 1));
        return fs::is_regular_file(file);
    }
    return false;
}
bool readD50(const fs::path& file, std::vector<D50::Patch>& patches, std::string& error) {
    std::ifstream in(file, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return D50::parseBank(bytes, patches, error);
}
// v47 user cartridges: <user data>/roms/d50/<cartridge>/<cartridge>.syx (one folder = one cartridge,
// as the user keeps them). The project's roms/ are only read, never written.
fs::path d50UserDir() { return stageUserDataDir() / "roms" / "d50"; }
std::string cleanCartridgeName(std::string name) {
    if (name.size() > 4 && (name.substr(name.size() - 4) == ".syx" || name.substr(name.size() - 4) == ".SYX")) name.resize(name.size() - 4);
    name.erase(std::remove_if(name.begin(), name.end(), [](char c) {
        return !(std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '_' || c == '-');
    }), name.end());
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    if (name.size() > 40) name.resize(40);
    return name;
}
/** Cartridge name: the folder that holds the dump (each folder is a cartridge), or the file
 *  name when it sits directly in a generic folder. */
std::string cartridgeName(const fs::path& file) {
    std::string folder = file.parent_path().filename().string();
    std::string upper = folder;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    std::string stem = file.stem().string();
    while (!stem.empty() && stem.back() == ' ') stem.pop_back();
    return (upper == "PATCHES" || upper == "ROMS" || upper == "D50" || upper == "MT32" || folder.empty()) ? stem : folder;
}
bool writeFile(const fs::path& file, const std::vector<uint8_t>& bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(out);
}
} // namespace

void StageApp::registerDx7Routes() {
    svr.Get("/api/synth/d50/banks", [](const httplib::Request&, httplib::Response& res) {
        // v47: one entry per cartridge. Dumps are listed project first, then user; the same bank
        // found twice (e.g. a copy under roms/mt32) is listed once.
        std::vector<std::pair<std::string, fs::path>> files;
        std::map<std::string, fs::path> roots;
        for (const auto& [key, root] : d50Roots()) {
            roots[key] = root;
            std::error_code ec;
            if (!fs::is_directory(root, ec)) continue;
            std::vector<fs::path> found;
            for (fs::recursive_directory_iterator it(root, ec), end; it != end; it.increment(ec)) {
                if (ec) break;
                std::string ext = it->path().extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                if (it->is_regular_file() && ext == ".syx") found.push_back(it->path());
            }
            std::sort(found.begin(), found.end());
            for (auto& f : found) files.emplace_back(key, f);
        }
        json banks = json::array();
        std::set<std::string> seen;
        for (const auto& [key, file] : files) {
            std::vector<D50::Patch> patches; std::string error;
            if (!readD50(file, patches, error) || patches.empty()) continue;
            std::string content;
            for (const auto& p : patches) content.append(reinterpret_cast<const char*>(p.data()), p.size());
            if (!seen.insert(content).second) continue;
            json list = json::array();
            for (size_t i = 0; i < patches.size(); ++i) {
                SonusDSP::D50PatchBytes bytes{};
                std::copy(patches[i].begin(), patches[i].end(), bytes.begin());
                // v45: which partials need the D-50 wave ROM (bits U1 U2 L1 L2)
                list.push_back({{"n", i + 1}, {"name", D50::patchName(patches[i])}, {"upper", D50::upperToneName(patches[i])},
                                {"lower", D50::lowerToneName(patches[i])}, {"mode", D50::keyModeName(patches[i])},
                                {"pcm", SonusDSP::d50PcmPartials(bytes)}, {"partials", SonusDSP::d50ActivePartials(bytes)}});
            }
            std::error_code ec;
            const auto rel = fs::relative(file, roots[key], ec).generic_string();
            std::error_code ec2;
            const bool writable = key == "user" && fs::equivalent(file.parent_path().parent_path(), d50UserDir(), ec2);
            banks.push_back({{"id", key + "/" + rel}, {"name", cartridgeName(file)}, {"source", key}, {"writable", writable},
                             {"patches", list}});
        }
        const auto st = SonusDSP::D50Pcm::status();
        res.set_content(json({{"ok", true}, {"banks", banks}, {"pcmLoaded", st.loaded}, {"pcmMessage", st.message},
                              {"userFolder", d50UserDir().string()}}).dump(), "application/json");
    });

    svr.Get("/api/synth/d50/status", [](const httplib::Request&, httplib::Response& res) {
        const auto st = SonusDSP::D50Pcm::status();
        res.set_content(json({{"ok", true}, {"pcmLoaded", st.loaded}, {"message", st.message}, {"folders", st.folders}}).dump(), "application/json");
    });

    // v45: live edit of a native D-50 patch. Body: { "layer": 0-3, "set": { "<offset 0-447>": value },
    // "hex": "<896 hex>" }. What sounds goes on (Patch::reconfigure), as a SysEx edit on the D-50.
    svr.Post("/api/synth/d50/edit", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT) {
            res.status = 400; res.set_content(R"json({"ok":false,"error":"Se requiere layer (0-3)"})json", "application/json"); return;
        }
        SonusDSP::D50PatchBytes bytes{};
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            if (!cfg.d50Native) {
                res.status = 409; res.set_content(R"json({"ok":false,"error":"La capa no tiene un patch D-50"})json", "application/json"); return;
            }
            bytes = cfg.d50Patch;
        }
        if (body.contains("hex") && body["hex"].is_string() && !SonusDSP::d50PatchFromHex(body["hex"].get<std::string>(), bytes)) {
            res.status = 400; res.set_content(R"json({"ok":false,"error":"Patch D-50 (hex) no valido"})json", "application/json"); return;
        }
        if (body.contains("set") && body["set"].is_object())
            for (const auto& [key, value] : body["set"].items()) {
                const int off = std::atoi(key.c_str());
                if (off < 0 || off >= SonusDSP::D50_PATCH_BYTES || !value.is_number()) continue;
                bytes[size_t(off)] = uint8_t(std::clamp(int(std::lround(value.get<double>())), 0, 127));
            }
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            SonusDSP::PatchChangeGuard hold(engine.multiSynth_);
            auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            cfg.d50Patch = bytes;
            cfg.d50Revision = SonusDSP::nextD50Revision();
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(json({{"ok", true}, {"layer", layer}, {"hex", SonusDSP::d50PatchToHex(bytes)}, {"name", SonusDSP::d50PatchName(bytes)}}).dump(), "application/json");
    });

    // v47: one D-50 engine. A patch always loads natively (PicoFaceD5) on layer A; the v38
    // translation into MT-32 timbres is gone (a "mode" field is ignored).
    // v47: with "layer" (0-3) the patch goes into that layer only (the other layers stay):
    // the D-50 is a layer engine. Without it, the whole synth becomes the patch (layer A).
    auto loadD50Layer = [this](int layer, const D50::Patch& patch, httplib::Response& res) {
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            {
                SonusDSP::PatchChangeGuard hold(engine.multiSynth_);
                auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
                std::copy(patch.begin(), patch.end(), cfg.d50Patch.begin());
                cfg.d50Serial = SonusDSP::nextD50Revision(); cfg.d50Revision = cfg.d50Serial;
                cfg.d50Native = true;
            }
            const std::string prefix = "L" + std::to_string(layer + 1) + "_";
            if (engine.multiSynth_.layers[size_t(layer)].cfg.synthesisType != 6) engine.applyParamById(prefix + "synthType", 6.f, false);
            engine.applyParamById(prefix + "en", 1.f, false);
            engine.applyParamById("synthEnabled", 1.f, false);
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(json({{"ok", true}, {"name", D50::patchName(patch)}, {"mode", D50::keyModeName(patch)}, {"layer", layer},
                              {"native", true}, {"pcmLoaded", SonusDSP::D50Pcm::status().loaded}}).dump(), "application/json");
    };
    auto loadD50 = [this](const D50::Patch& patch, httplib::Response& res) {
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            if (!restoreModulePatch(1, D50::toNativeParams(patch))) {
                res.status = 500;
                res.set_content(R"json({"ok":false,"error":"No se pudo aplicar el patch"})json", "application/json");
                return;
            }
            engine.applyParamById("synthEnabled", 1.f, false);
            moduleDirty[1].store(true);
            selectedSoundRefs["synthPreset"] = json{{"name", D50::patchName(patch)}, {"kind", "D-50"}};
            paramRevCounter.fetch_add(1);
        }
        res.set_content(json({{"ok", true}, {"name", D50::patchName(patch)}, {"mode", D50::keyModeName(patch)},
                              {"native", true}, {"pcmLoaded", SonusDSP::D50Pcm::status().loaded}}).dump(), "application/json");
    };

    svr.Post("/api/synth/d50/load", [loadD50, loadD50Layer](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        const std::string bank = body.is_object() ? body.value("bank", std::string()) : std::string();
        const int number = body.is_object() ? body.value("patch", 0) : 0;
        fs::path file; std::vector<D50::Patch> patches; std::string error;
        if (!resolveD50(bank, file) || !readD50(file, patches, error) || number < 1 || number > int(patches.size())) {
            res.status = 400;
            res.set_content(json({{"ok", false}, {"error", error.empty() ? "Banco o patch del D-50 no valido" : error}}).dump(), "application/json");
            return;
        }
        if (layer >= 0 && layer < SYNTH_LAYER_COUNT) loadD50Layer(layer, patches[size_t(number - 1)], res);
        else loadD50(patches[size_t(number - 1)], res);
    });

    svr.Post("/api/synth/d50/init", [loadD50, loadD50Layer](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        if (layer >= 0 && layer < SYNTH_LAYER_COUNT) loadD50Layer(layer, D50::initPatch(), res);
        else loadD50(D50::initPatch(), res);
    });

    // v47: stores the layer's D-50 patch (as edited) in slot 1-64 of a user cartridge. A new
    // cartridge starts as 64 INIT patches. The project's roms/ (the user's originals) are never written.
    svr.Post("/api/synth/d50/save", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        const int slot = body.is_object() ? body.value("slot", 0) : 0;
        const std::string cartridge = cleanCartridgeName(body.is_object() ? body.value("cartridge", std::string()) : std::string());
        const std::string name = body.is_object() ? body.value("name", std::string()) : std::string();
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT || slot < 1 || slot > 64 || cartridge.empty()) {
            res.status = 400;
            res.set_content(R"json({"ok":false,"error":"Se requieren layer (0-3), cartucho y posicion (1-64)"})json", "application/json");
            return;
        }
        D50::Patch patch{};
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            if (!cfg.d50Native) {
                res.status = 409; res.set_content(R"json({"ok":false,"error":"La capa no tiene un patch D-50"})json", "application/json"); return;
            }
            std::copy(cfg.d50Patch.begin(), cfg.d50Patch.end(), patch.begin());
        }
        if (!name.empty()) D50::setPatchName(patch, name);
        const fs::path file = d50UserDir() / cartridge / (cartridge + ".syx");
        std::vector<D50::Patch> patches; std::string error;
        std::error_code ec;
        if (fs::exists(file, ec) && !readD50(file, patches, error)) {
            res.status = 409;
            res.set_content(json({{"ok", false}, {"error", "El cartucho existente no se puede leer: " + error}}).dump(), "application/json");
            return;
        }
        while (patches.size() < 64) patches.push_back(D50::initPatch());
        patches[size_t(slot - 1)] = patch;
        if (!writeFile(file, D50::writeBank(patches))) {
            res.status = 500; res.set_content(R"json({"ok":false,"error":"No se pudo guardar el cartucho"})json", "application/json"); return;
        }
        if (!name.empty()) {                                      // the layer shows the new name too
            std::lock_guard<std::mutex> lock(dataMutex);
            SonusDSP::PatchChangeGuard hold(engine.multiSynth_);
            auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            std::copy(patch.begin(), patch.end(), cfg.d50Patch.begin());
            cfg.d50Revision = SonusDSP::nextD50Revision();
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        std::error_code ec2;
        res.set_content(json({{"ok", true}, {"bank", "user/" + fs::relative(file, stageUserDataDir() / "roms", ec2).generic_string()},
                              {"slot", slot}, {"name", D50::patchName(patch)}}).dump(), "application/json");
    });

    // v47: installs a D-50 bank dump as a new user cartridge (its own folder). The file is kept
    // byte for byte; an existing cartridge of the same name is not replaced.
    svr.Post("/api/synth/d50/install", [](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const std::string name = cleanCartridgeName(body.is_object() ? body.value("name", std::string()) : std::string());
        const std::string hex = body.is_object() ? body.value("hex", std::string()) : std::string();
        std::vector<uint8_t> bytes; std::vector<D50::Patch> patches; std::string error;
        if (name.empty() || !hexToBytes(hex, bytes) || !D50::parseBank(bytes, patches, error) || patches.empty()) {
            res.status = 400;
            res.set_content(json({{"ok", false}, {"error", error.empty() ? "No es un banco .syx del D-50" : error}}).dump(), "application/json");
            return;
        }
        const fs::path dir = d50UserDir() / name;
        std::error_code ec;
        if (fs::exists(dir, ec)) {
            res.status = 409;
            res.set_content(json({{"ok", false}, {"error", "Ya existe un cartucho llamado " + name}}).dump(), "application/json");
            return;
        }
        if (!writeFile(dir / (name + ".syx"), bytes)) {
            res.status = 500; res.set_content(R"json({"ok":false,"error":"No se pudo instalar el cartucho"})json", "application/json"); return;
        }
        res.set_content(json({{"ok", true}, {"name", name}, {"patches", patches.size()}}).dump(), "application/json");
    });

    svr.Get("/api/synth/dx7/banks", [](const httplib::Request&, httplib::Response& res) {
        json banks = json::array();
        for (const auto& [source, dir] : {std::pair{std::string("factory"), dx7FactoryDir()}, std::pair{std::string("user"), dx7UserDir()}}) {
            std::error_code ec;
            std::vector<fs::path> files;
            for (const auto& entry : fs::directory_iterator(dir, ec))
                if (entry.is_regular_file() && entry.path().extension() == ".syx") files.push_back(entry.path());
            std::sort(files.begin(), files.end());
            for (const auto& f : files) { auto b = bankJson(source, f); if (!b.is_null()) banks.push_back(b); }
        }
        res.set_content(json({{"ok", true}, {"banks", banks}}).dump(), "application/json");
    });

    svr.Post("/api/synth/dx7/load", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        const int index = body.is_object() ? body.value("voice", -1) : -1;
        const std::string bank = body.is_object() ? body.value("bank", std::string()) : std::string();
        fs::path file;
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT || index < 0 || !resolveBank(bank, file)) {
            res.status = 400;
            res.set_content(R"json({"ok":false,"error":"Se requiere layer (0-3), bank y voice validos"})json", "application/json");
            return;
        }
        std::vector<SonusDSP::Dx7Voice> voices; std::string error;
        if (!readCartridge(file, voices, error) || index >= int(voices.size())) {
            res.status = 400;
            res.set_content(json({{"ok", false}, {"error", error.empty() ? "Voz fuera de rango" : error}}).dump(), "application/json");
            return;
        }
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const std::string prefix = "L" + std::to_string(layer + 1) + "_";
            SonusDSP::PatchChangeGuard hold(engine.multiSynth_);   // 155-byte voice: never read half-written
            auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            cfg.dx7Voice = voices[size_t(index)];
            cfg.dx7Revision = SonusDSP::nextDx7Revision();
            engine.applyParamById(prefix + "synthType", 5.f, false);
            engine.applyParamById(prefix + "en", 1.f, false);
            engine.applyParamById("synthEnabled", 1.f, false);
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(json({{"ok", true}, {"layer", layer}, {"name", SonusDSP::dx7VoiceName(voices[size_t(index)])}}).dump(), "application/json");
    });

    // v38 DX7 voice editor: edits the layer's VCED bytes (the msfa engine is untouched; the
    // audio thread reloads the voice when dx7Revision changes). Body:
    //   { "layer": 0-3, "set": { "<byte offset 0-155>": value, ... } }  and/or  { "hex": "<312 hex>" }
    // Values are clamped to the DX7 range of each byte; the name (145-154) takes ASCII 32-126.
    svr.Post("/api/synth/dx7/edit", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT) {
            res.status = 400; res.set_content(R"json({"ok":false,"error":"Se requiere layer (0-3)"})json", "application/json"); return;
        }
        auto maxOf = [](int off) -> int {
            if (off < 126) {
                static const int op[21] = {99,99,99,99, 99,99,99,99, 99,99,99, 3,3, 7, 3, 7, 99, 1, 31, 99, 14};
                return op[off % 21];
            }
            if (off < 134) return 99;                 // pitch EG rates / levels
            static const int g[11] = {31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};   // 134-144
            if (off <= 144) return g[off - 134];
            if (off <= 154) return 126;              // name
            return 63;                               // 155: operator on/off mask
        };
        SonusDSP::Dx7Voice voice;
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            voice = engine.multiSynth_.layers[size_t(layer)].cfg.dx7Voice;
        }
        if (body.contains("hex") && body["hex"].is_string() && !SonusDSP::dx7FromHex(body["hex"].get<std::string>(), voice)) {
            res.status = 400; res.set_content(R"json({"ok":false,"error":"Voz DX7 (hex) no valida"})json", "application/json"); return;
        }
        if (body.contains("set") && body["set"].is_object())
            for (const auto& [key, value] : body["set"].items()) {
                const int off = std::atoi(key.c_str());
                if (off < 0 || off >= SonusDSP::DX7_VOICE_BYTES || !value.is_number()) continue;
                int v = std::clamp(int(std::lround(value.get<double>())), 0, maxOf(off));
                if (off >= 145 && off <= 154) v = std::clamp(v, 32, 126);
                voice[size_t(off)] = uint8_t(v);
            }
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            SonusDSP::PatchChangeGuard hold(engine.multiSynth_);
            auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            cfg.dx7Voice = voice;
            cfg.dx7Revision = SonusDSP::nextDx7Revision();
            if (cfg.synthesisType != 5) engine.applyParamById("L" + std::to_string(layer + 1) + "_synthType", 5.f, false);
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(json({{"ok", true}, {"layer", layer}, {"hex", SonusDSP::dx7ToHex(voice)}, {"name", SonusDSP::dx7VoiceName(voice)}}).dump(), "application/json");
    });

    svr.Post("/api/synth/dx7/import", [](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        std::string name = body.is_object() ? body.value("name", std::string()) : std::string();
        const std::string hex = body.is_object() ? body.value("hex", std::string()) : std::string();
        name.erase(std::remove_if(name.begin(), name.end(), [](char c) {
            return !(std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '_' || c == '-' || c == '.');
        }), name.end());
        if (name.size() > 4 && name.substr(name.size() - 4) == ".syx") name.resize(name.size() - 4);
        std::vector<uint8_t> bytes; std::vector<SonusDSP::Dx7Voice> voices; std::string error;
        if (name.empty() || !hexToBytes(hex, bytes) || !SonusDSP::parseDx7Sysex(bytes, voices, error)) {
            res.status = 400;
            res.set_content(json({{"ok", false}, {"error", error.empty() ? "Archivo .syx no valido" : error}}).dump(), "application/json");
            return;
        }
        const fs::path file = dx7UserDir() / (name + ".syx");
        std::ofstream out(file, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        if (!out) { res.status = 500; res.set_content(R"({"ok":false,"error":"No se pudo guardar el cartucho"})", "application/json"); return; }
        out.close();
        res.set_content(json({{"ok", true}, {"bank", bankJson("user", file)}}).dump(), "application/json");
    });

    svr.Get("/api/synth/mt32/status", [](const httplib::Request&, httplib::Response& res) {
        const auto st = SonusDSP::Mt32Roms::status();
        res.set_content(json({{"ok", true}, {"loaded", st.loaded}, {"control", st.control}, {"pcm", st.pcm},
            {"message", st.message}, {"folders", st.folders}, {"sounds", st.sounds}}).dump(), "application/json");
    });

    svr.Post("/api/synth/mt32/load", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        const int program = body.is_object() ? body.value("program", -1) : -1;
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT || program < 0 || program > 127) {
            res.status = 400;
            res.set_content(R"json({"ok":false,"error":"Se requiere layer (0-3) y program (0-127)"})json", "application/json");
            return;
        }
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const std::string prefix = "L" + std::to_string(layer + 1) + "_";
            engine.multiSynth_.layers[size_t(layer)].cfg.mt32Program = program;
            engine.multiSynth_.layers[size_t(layer)].cfg.mt32Custom = false;      // ROM timbre
            engine.applyParamById(prefix + "synthType", 6.f, false);
            engine.multiSynth_.layers[size_t(layer)].cfg.d50Native = false;       // v45: MT-32, not a D-50 patch (after the type: v47)
            engine.applyParamById(prefix + "en", 1.f, false);
            engine.applyParamById("synthEnabled", 1.f, false);
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        const auto st = SonusDSP::Mt32Roms::status();
        res.set_content(json({{"ok", true}, {"layer", layer}, {"program", program}, {"romsLoaded", st.loaded},
            {"name", program < int(st.sounds.size()) ? st.sounds[size_t(program)] : std::string()}}).dump(), "application/json");
    });

    // v38 MT-32 timbre editor. Body: { "layer": 0-3, "set": { "<offset 0-245>": value },
    // "hex": "<492 hex>", "init": "rom" | "saw", "revert": true }. Without a custom timbre
    // the edit starts from the ROM timbre of the layer's program (INIT SAW without ROMs).
    svr.Post("/api/synth/mt32/edit", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT) {
            res.status = 400; res.set_content(R"json({"ok":false,"error":"Se requiere layer (0-3)"})json", "application/json"); return;
        }
        SonusDSP::Mt32Timbre timbre;
        bool custom = false;
        int program = 0;
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            timbre = cfg.mt32Timbre; custom = cfg.mt32Custom; program = cfg.mt32Program;
        }
        const bool revert = body.value("revert", false);
        const std::string init = body.value("init", std::string());
        if (!revert) {
            if (init == "saw") timbre = SonusDSP::mt32InitTimbre();
            else if (init == "rom" || !custom) {
                if (!SonusDSP::Mt32Roms::readTimbre(program, timbre)) timbre = SonusDSP::mt32InitTimbre();
            }
            if (body.contains("hex") && body["hex"].is_string() && !SonusDSP::mt32TimbreFromHex(body["hex"].get<std::string>(), timbre)) {
                res.status = 400; res.set_content(R"json({"ok":false,"error":"Timbre MT-32 (hex) no valido"})json", "application/json"); return;
            }
            if (body.contains("set") && body["set"].is_object())
                for (const auto& [key, value] : body["set"].items()) {
                    const int off = std::atoi(key.c_str());
                    if (off < 0 || off >= SonusDSP::MT32_TIMBRE_BYTES || !value.is_number()) continue;
                    timbre[size_t(off)] = uint8_t(std::clamp(int(std::lround(value.get<double>())), 0, 127));
                }
            SonusDSP::mt32ClampTimbre(timbre);
        }
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            SonusDSP::PatchChangeGuard hold(engine.multiSynth_);
            auto& cfg = engine.multiSynth_.layers[size_t(layer)].cfg;
            cfg.mt32Custom = !revert;
            if (!revert) cfg.mt32Timbre = timbre;
            cfg.mt32Revision = SonusDSP::nextMt32Revision();
            if (cfg.synthesisType != 6) engine.applyParamById("L" + std::to_string(layer + 1) + "_synthType", 6.f, false);
            cfg.d50Native = false;                                                // v45: an MT-32 timbre again (after the type: v47)
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        const auto st = SonusDSP::Mt32Roms::status();
        res.set_content(json({{"ok", true}, {"layer", layer}, {"custom", !revert}, {"hex", SonusDSP::mt32TimbreToHex(timbre)},
            {"name", SonusDSP::mt32TimbreName(timbre)}, {"romsLoaded", st.loaded}}).dump(), "application/json");
    });

    auto modJson = [this]() {
        json list = json::array();
        for (const auto& c : engine.multiSynth_.getModMatrix())
            list.push_back({{"source", c.source}, {"target", c.target}, {"amount", c.amount}, {"bipolar", c.bipolar}, {"curve", c.curve}});
        json sources = json::array();
        for (int s = 0; s < SonusDSP::MOD_SOURCE_COUNT; ++s)
            sources.push_back({{"id", s}, {"name", SonusDSP::modSourceName(s)}, {"voice", SonusDSP::modSourceIsVoice(s)}, {"bipolar", SonusDSP::modSourceIsBipolar(s)}});
        json targets = json::array();
        for (const auto& t : SonusDSP::modTargets()) targets.push_back({{"suffix", t.suffix}, {"voice", t.voice != SonusDSP::MVT_NONE || t.vfield >= 0}});
        return json({{"ok", true}, {"connections", list}, {"sources", sources}, {"targets", targets}, {"max", SonusDSP::MOD_MAX_CONNECTIONS}});
    };
    svr.Get("/api/synth/mod", [modJson](const httplib::Request&, httplib::Response& res) {
        res.set_content(modJson().dump(), "application/json");
    });
    svr.Post("/api/synth/mod", [this, modJson](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        if (!body.is_object() || !body.contains("connections") || !body["connections"].is_array()) {
            res.status = 400;
            res.set_content(R"json({"ok":false,"error":"Se requiere connections: []"})json", "application/json");
            return;
        }
        std::vector<ModConnectionSpec> specs;
        for (const auto& c : body["connections"]) if (c.is_object())
            specs.push_back({c.value("source", 0), c.value("target", std::string()), c.value("amount", .25f), c.value("bipolar", false), c.value("curve", 0)});
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            engine.multiSynth_.setModMatrix(specs);
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(modJson().dump(), "application/json");
    });

    // INIT / PASTE one synth layer: {layer, config} (config null = default layer).
    svr.Post("/api/synth/layer", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const int layer = body.is_object() ? body.value("layer", -1) : -1;
        if (layer < 0 || layer >= SYNTH_LAYER_COUNT) {
            res.status = 400;
            res.set_content(R"json({"ok":false,"error":"Se requiere layer (0-3)"})json", "application/json");
            return;
        }
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const json config = body.contains("config") && body["config"].is_object() ? body["config"] : json::object();
            engine.applySynthLayerJson(size_t(layer), config);
            // v38 INIT CAPA: the layer's own LFO (LFO A for layer A…) is reset with it.
            if (body.value("init", false) && layer < SYNTH_NUM_LFOS) engine.multiSynth_.lfos[size_t(layer)] = SynthLFO{};
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(R"json({"ok":true})json", "application/json");
    });

    svr.Post("/api/synth/dx7/delete", [](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        const std::string bank = body.is_object() ? body.value("bank", std::string()) : std::string();
        fs::path file;
        if (bank.rfind("user/", 0) != 0 || !resolveBank(bank, file)) {
            res.status = 400;
            res.set_content(R"({"ok":false,"error":"Solo se pueden borrar cartuchos de usuario"})", "application/json");
            return;
        }
        std::error_code ec; fs::remove(file, ec);
        res.set_content(json({{"ok", !ec}}).dump(), "application/json");
    });
}
