#include "app/UserDataPaths.h"
#include "dsp/Mt32Engine.h"
#include "dsp/D50Engine.h"
#include "app/StageApp.h"
#include "app/SplashScreen.h"
#include <random>
#include <algorithm>
#include <functional>
#include "loaders/DecodedSampleCache.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <thread>

void bootStep(const char* msg) {
    splash::status(msg);                           // v54: the start-up window shows each step
    std::cerr << "[BOOT] " << msg << std::endl;
    std::ofstream trace("startup_trace.log", std::ios::app);
    if(trace) trace << msg << std::endl;
}

StageApp::StageApp(int argc, char* argv[], StageAppOptions options) : options_(std::move(options)) {
    bootStep("Motor DSP creado y buffers inicializados");
    {
        // MT-32 ROMs (the user's own dumps) must be loaded before the audio device
        // opens: the synth layers create their emulated MT-32s at that sample rate.
        const auto projectRoms = (fs::path(findUiDir()).parent_path() / "roms/mt32").generic_string();
        const auto userRoms = (stageUserDataDir() / "roms/mt32").generic_string();
        std::error_code ec; fs::create_directories(userRoms, ec);
        SonusDSP::Mt32Roms::load({projectRoms, userRoms});
        bootStep(SonusDSP::Mt32Roms::status().message.c_str());
    }
    {
        // v45: the D-50's wave ROMs (the user's own dumps; PCM partials only: synth
        // partials need none), decoded once before the synth layers create their engines.
        const auto projectRoms = (fs::path(findUiDir()).parent_path() / "roms/d50").generic_string();
        const auto userRoms = (stageUserDataDir() / "roms/d50").generic_string();
        std::error_code ec; fs::create_directories(userRoms, ec);
        SonusDSP::D50Pcm::load({projectRoms, userRoms});
        bootStep(SonusDSP::D50Pcm::status().message.c_str());
    }
    // OSC listens on a fixed port: the app only (several plug-in instances would collide).
    if(!options_.plugin && SonusDSP::Edition::kCanMap) oscMapper.startOscServer(9000);

    // Flags ("--lan") are not positional; the first other argument is the library.
    libraryRootDir = "./samples";
    for(int i=1;i<argc;++i){
        const std::string arg=argv[i];
        if(arg=="--lan")httpLanAccess=true;
        else if(arg.rfind("--",0)!=0){libraryRootDir=arg;break;}
    }
    for(int i=1;i<argc;++i){
        const std::string arg=argv[i];
        if(arg=="--lan")httpLanAccess=true;                       // after the library arg too
        else if(arg=="--headless")uiMode=UiMode::Headless;        // server only (tests, remote)
        else if(arg=="--browser")uiMode=UiMode::Browser;          // the console in the browser
        else if(arg=="--web")webAccessForced=true;                // browsers allowed this session
    }
    if(uiMode!=UiMode::Window)webAccessForced=true;               // they reach the API over HTTP
    {   // v32.4 per-session token of the native window (128 random bits, hex)
        std::random_device rd; static const char* hex="0123456789abcdef";
        for(int i=0;i<32;++i)sessionToken.push_back(hex[rd()%16]);
    }
    httpBindAddress=httpLanAccess?"0.0.0.0":"127.0.0.1";
    if (!fs::exists(libraryRootDir)) libraryRootDir = ".";

    // Original samples stay where the user keeps them; cached PCM is derived data.
    sampleLibraryConfig={{"version",1},{"roots",json::array()},
        {"files",json::array()}, {"cacheDir",(stageUserDataDir()/"pcm-cache").string()}};
    if(fs::is_regular_file(sampleLibraryFile)){
        try {std::ifstream f(sampleLibraryFile);auto previous=json::parse(f);
            if(previous.is_object()&&previous.value("version",0)==1){
                for(const char* key:{"roots","files"})
                    if(previous.contains(key)&&previous[key].is_array())
                        sampleLibraryConfig[key]=previous[key];
                if(previous.contains("cacheDir")&&previous["cacheDir"].is_string())
                    sampleLibraryConfig["cacheDir"]=previous["cacheDir"];
            }
        }catch(...){std::cerr<<"[Library] Índice ilegible; se usarán valores seguros.\n";}
    }
    {auto dir=fs::path(sampleLibraryConfig.value("cacheDir",std::string{}));
     if(dir.empty()||!dir.is_absolute())dir=stageUserDataDir()/"pcm-cache";
     std::error_code ec;fs::create_directories(dir,ec);
     if(ec){dir=stageUserDataDir()/"pcm-cache";fs::create_directories(dir,ec);}
     sampleLibraryConfig["cacheDir"]=dir.string();
     DecodedSampleCache::setDirectory(dir);
     BankLoader::setNpnoCacheDirectory(dir);
    }
    refreshSampleSearchRoots();   // v34: before any program restores its samples
    {
        std::ifstream in(relocationFile);
        if(in)try{
            const auto history=json::parse(in);
            if(history.is_array())for(const auto& e:history){
                if(!e.is_object())continue;
                const auto oldPath=fs::path(e.value("oldRoot",std::string{}));
                const auto newPath=fs::path(e.value("newRoot",std::string{}));
                if(oldPath.is_absolute()&&newPath.is_absolute())
                    relocatedPaths.emplace_back(oldPath.lexically_normal(),newPath.lexically_normal());
            }
        }catch(...){}
    }
    if(fs::is_regular_file(libraryIndexFile))try{
        std::ifstream f(libraryIndexFile);const auto j=json::parse(f);
        if(j.is_object()&&j.value("version",0)==1&&j.contains("items")&&j["items"].is_array()){
            indexedItems=j["items"];indexedSignature=j.value("signature",std::string{});
        }
    }catch(...){indexedItems=json::array();}

    soundLibrary={{"version",2},{"sounds",json::array()}};
    if(fs::is_regular_file(soundsFilePath))try{
        std::ifstream f(soundsFilePath);auto data=json::parse(f);
        if(data.is_object()&&data.value("version",0)==2&&data.contains("sounds")&&data["sounds"].is_array())
            soundLibrary=std::move(data);
    }catch(...){std::cerr<<"[SOUNDS] No se pudo abrir la biblioteca; archivo original conservado.\n";}
    selectedSoundRefs=json{{"piano",nullptr},{"synth",nullptr},{"organ",nullptr}};
    ensurePianoSoundRefs();
    if (fs::exists(programsFilePath)) {
        try {
            std::ifstream pf(programsFilePath);
            userPrograms = json::parse(pf);
        } catch (...) {}
    }
    migrateSoundsV35();   // before slot 1 restores its Sound references
    migrateFactoryBankV40();   // v40 factory bank: old factory numbers no longer apply
    retireOldShimmersV35();

    bootStep("Banco de programas leido: iniciando restauracion del slot 1");
    bool loadedFromProgram1 = false;
    if (userPrograms.is_array() && userPrograms.size() >= 8 && userPrograms[0].is_object()) {
        const auto& prog0 = userPrograms[0];
        if(prog0.contains("soundRefs")&&prog0["soundRefs"].is_object())
            selectedSoundRefs=prog0["soundRefs"];
        ensurePianoSoundRefs();
        loadedFromProgram1 = restorePianoLayerSources(prog0, engine, libraryRootDir, statusMsg);
        bootStep("Muestras del slot 1 restauradas; aplicando parametros");
        if (prog0.contains("params")) {
            engine.applyPreset(deserializeParams(prog0["params"], engine.getCurrentParams()));
        }
        restoreSoundEdited(prog0.value("soundEdited", json()));
        bootStep("Parametros del slot 1 aplicados");
        // A program may intentionally contain only synth / organ, with no piano.
        if (prog0.value("sourcePath", std::string{}).empty()) loadedFromProgram1 = true;
    }

    if (!loadedFromProgram1) {
        if (auto loaded=instPool.getOrLoad(libraryRootDir,statusMsg)) {
            engine.setInstrument(loaded);
            std::cout << "[Inicio] " << statusMsg << "\n";
        }
    }

    // v56: the bank has 16 global programs. A larger bank is copied once, untouched, to
    // programs_<N>slots_backup.json before trimming.
    if (userPrograms.is_array() && userPrograms.size() > static_cast<size_t>(kProgramSlots)) {
        const fs::path backup = fs::path(programsFilePath).parent_path() /
            ("programs_" + std::to_string(userPrograms.size()) + "slots_backup.json");
        std::error_code ec;
        if (!fs::exists(backup, ec) && !saveJsonAtomic(backup, userPrograms))
            std::cerr << "[PROGRAMS] No se pudo crear la copia del banco; se conserva el archivo sin recortar\n";
        else {
            json trimmed = json::array();
            for (int i = 0; i < kProgramSlots; ++i) trimmed.push_back(userPrograms[i]);
            userPrograms = std::move(trimmed);
            if (!saveJsonAtomic(programsFilePath, userPrograms))
                std::cerr << "[PROGRAMS] No se pudo guardar el banco de programas\n";
        }
    }

    if (userPrograms.is_array() && !userPrograms.empty() && userPrograms.size() < static_cast<size_t>(kProgramSlots)) {
        // v56: a smaller bank (the 8-slot bank of v30–v55) keeps every program as it is; the new
        // slots are added EMPTY. The original file is copied once first.
        const size_t before = userPrograms.size();
        const fs::path backup = fs::path(programsFilePath).parent_path() /
            ("programs_" + std::to_string(before) + "slots_backup.json");
        std::error_code ec;
        if (!fs::exists(backup, ec) && !saveJsonAtomic(backup, userPrograms))
            std::cerr << "[PROGRAMS] No se pudo crear la copia del banco de " << before << " slots\n";
        for (int i = int(before); i < kProgramSlots; ++i) userPrograms.push_back(emptyProgramSlot(i));
        if (!saveJsonAtomic(programsFilePath, userPrograms))
            std::cerr << "[PROGRAMS] No se pudo guardar el banco de " << kProgramSlots << " programas\n";
        else std::cout << "[PROGRAMS] Banco ampliado de " << before << " a " << kProgramSlots << " slots (nuevos vacios)\n";
    }

    if (!userPrograms.is_array() || userPrograms.empty()) {
        // First run: slots 1–8 start with the loaded instrument (as before), 9–16 empty.
        userPrograms = json::array();
        auto inst = engine.getInstrument();
        std::string normPath = inst ? resolveSavedSamplePath(fs::path(inst->sourcePath)).generic_string() : "";
        for (int i = 0; i < kProgramSlots; ++i) {
            if (i >= 8) { userPrograms.push_back(emptyProgramSlot(i)); continue; }
            userPrograms.push_back({
                {"slot", i + 1}, {"name", inst ? inst->name : ("Program " + std::to_string(i + 1))},
                {"sourcePath", normPath},
                {"fileName", inst ? fs::path(inst->sourcePath).filename().string() : ""},
                {"pianoLayers", serializePianoLayerSources(engine)},
                {"params", serializeParams(engine.getCurrentParams())}
            });
        }
        if(!saveJsonAtomic(programsFilePath,userPrograms))
            std::cerr<<"[PROGRAMS] No se pudo guardar el archivo en disco\n";
    }

    currentProgramName = userPrograms[0].value("name", std::string("Program 1"));
    validateSetlist();   // v32.4: warn now, not when the pad is pressed on stage

    // Warm all piano layers referenced by setlist slots 2..16 (v56: all 16 programs). This worker
    // only calls the control-thread InstrumentPool; it never runs in RtAudio. Empty slots are skipped.
    std::vector<std::pair<std::string,int>> setlistPaths;
    for(size_t slot=1;slot<std::min<size_t>(kProgramSlots,userPrograms.size());++slot){
        const auto& program=userPrograms[slot];
        if(isEmptyProgram(program))continue;
        const auto appendPath=[&](const std::string& saved,const std::string& filename,int sf2Preset){
            const fs::path resolved=resolveProgramSample(saved,filename);
            if(!resolved.empty())setlistPaths.emplace_back(resolved.generic_string(),sf2Preset);
        };
        if(program.contains("pianoLayers") && program["pianoLayers"].is_array()){
            for(const auto& layer:program["pianoLayers"]){
                if(layer.is_object())appendPath(layer.value("sourcePath",std::string{}),
                                                layer.value("fileName",std::string{}),
                                                layer.value("sf2Preset",-1));
            }
        }else appendPath(program.value("sourcePath",std::string{}),
                         program.value("fileName",std::string{}),-1);
    }
    instPool.preloadSetlistAsync(setlistPaths);

    bootStep("Inicializando hardware de audio y MIDI");
    hw = options_.makeBackend ? options_.makeBackend(engine) : makeHostedAudioBackend(engine);
    bootStep("Hardware inicializado");

    if (fs::exists(tagsFilePath)) {
        try {
            std::ifstream tf(tagsFilePath);
            sampleTags = json::parse(tf);
        } catch (...) {}
    }
    if (!sampleTags.is_object()) sampleTags = json::object();

    installHttpGuard();

    for(int i=0;i<kProgramSlots;++i){
        const std::string id=std::string("programSlot")+(i<9?"0":"")+std::to_string(i+1);
        engine.getRegistry().registerParam(id,0.f,1.f,[this,i](float v){
            if(v>=0.5f)requestedMidiProgram.store(i,std::memory_order_release);
        });
    }
    // v32.4 PANIC (mappable to a pad / footswitch) and MIDI CLOCK follow (persisted).
    // v40: the same panic() as the PANIC button (it also centres the mod wheel now).
    engine.getRegistry().registerParam("panic",0.f,1.f,[this](float v){
        if(v>=0.5f) panic("mapping");
    });
    engine.getRegistry().registerParam("midiClockSync",0.f,1.f,[this](float v){
        engine.setMidiClockSync(v>=0.5f); saveSystemSettings();
    });
    loadSystemSettings();
    // v32.4 session recovery: the lock file survives only an unexpected exit.
    sessionDir = stageUserDataDir()/"session";
    if(!options_.plugin){   // the DAW project is the plug-in's session (no lock / autosave)
        std::error_code ec; fs::create_directories(sessionDir,ec);
        const fs::path pending=sessionDir/"recovery.json", autosave=sessionDir/"autosave.json";
        if(fs::exists(sessionDir/"running.lock",ec) && fs::exists(autosave,ec)){
            // Set the crashed session aside: the new session's autosave must not overwrite it.
            // v40: a recovery left for later is archived first, never overwritten.
            std::string error;
            bool freeSlot=!fs::exists(pending,ec) || archiveSessionFile(pending,error);
            if(!freeSlot) std::cerr<<"[SESSION] no se pudo archivar la recuperacion pendiente: "<<error<<"\n";
            bool kept=false;
            if(freeSlot){
                ec.clear(); fs::rename(autosave,pending,ec);
                if(ec){ ec.clear(); kept=fs::copy_file(autosave,pending,fs::copy_options::overwrite_existing,ec) && !ec; }
                else kept=true;
                if(!kept) std::cerr<<"[SESSION] no se pudo apartar el autoguardado: "<<ec.message()<<"\n";
            }
            // The pending recovery could not be moved: keep the new one in the archive instead.
            if(!kept) kept=archiveSessionFile(autosave,error);
            if(!kept){
                autosaveBlocked=true;   // never overwrite the only copy of the crashed session
                std::cerr<<"[SESSION] autoguardado desactivado en esta sesion para no perder "<<autosave.string()<<": "<<error<<"\n";
            }
        }
        // A pending recovery (this crash, or one left for later) is offered on every start.
        sessionRecovery=readRecoveryInfo();
        if(!sessionRecovery.is_null())
            std::cout<<"[SESSION] Recuperacion de sesion pendiente ("<<sessionRecovery.value("savedAt",std::string("?"))<<")\n";
        std::ofstream lockFile(sessionDir/"running.lock");
        lockFile<<"running\n";
        if(!lockFile) std::cerr<<"[SESSION] no se pudo escribir running.lock: no se detectaran cierres inesperados\n";
    }
    // Studio inserts are configurable slots. Only parameter values and bypass can
    // be mapped in real time; FX type changes require building a DSP off-thread.
    for(int rack=0;rack<STUDIO_RACK_COUNT;++rack)for(int slot=0;slot<STUDIO_SLOTS;++slot){
        const auto prefix="studioSlot"+std::to_string(rack)+"_"+std::to_string(slot)+"_";
        for(int param=0;param<STUDIO_PARAM_COUNT;++param)
            engine.getRegistry().registerParam(prefix+"p"+std::to_string(param),0.f,1.f,
                [this,rack,slot,param](float v){engine.setStudioSlot(rack,slot,param<16?param+2:param+3,v);});
        // Bypass changes may allocate audio DSP; intentionally not MIDI-mappable.
    }
    // Program 1 was restored above: load SYSTEM mappings, then program 1's own.
    loadControlMappings();
    if(userPrograms.is_array() && !userPrograms.empty()) restoreProgramMappings(userPrograms[0]);
    engine.getMappings().setWriteListener([this](const std::string& id){ markParamEdited(id); });
    syncMappingValues();

    // Factory files are bundled read-only; user edits live in the user data folder.
    // Legacy user presets are migrated once, without overwriting existing user files.
    for(const auto& [legacy,modern]:{
        std::pair<const char*,std::string>{"synth_presets.json",synthPresetsPath},
        std::pair<const char*,std::string>{"organ_presets.json",organPresetsPath}}){
        std::error_code ec;
        if(!fs::exists(modern)&&fs::exists(legacy))fs::copy_file(legacy,modern,ec);
    }

    loadUserWavetables();     // v37: before any program can select an imported table
    registerPageRoutes();
    registerLibraryRoutes();
    registerProgramRoutes();
    registerHardwareRoutes();
    registerPianoRoutes();
    registerSoundRoutes();
    registerSynthRoutes();
    registerDx7Routes();
    registerEngineRoutes();
    registerOrganRoutes();

    // /ws publisher: reads the same data as GET /api/state, under the same mutex.
    hub = std::make_unique<StateHub>(
        [this] { std::lock_guard<std::mutex> lock(dataMutex); return liveStateJson(); },
        [this] { std::lock_guard<std::mutex> lock(dataMutex); return serializeParams(engine.getCurrentParams()); });
    registerRealtimeRoutes();
    registerBrowserRoutes();
    registerMappingRoutes();
    registerMidiRoutingRoutes();
    registerAboutRoutes();
    compileMidiRoutes();
}

StageApp::~StageApp() { stopServices(); }   // threads must stop before the members go

bool StageApp::startServices(const std::string& bindAddress, int port) {
    if(servicesRunning_.exchange(true)) return true;
    httpStopping_=false;
    // MIDI program changes are deferred to a worker so decoding SF2/SFZ cannot
    // block MIDI input or the audio callback. Latest selection wins.
    programWorker_=std::thread([this]{
        while(servicesRunning_.load(std::memory_order_acquire)){
            int requested=requestedMidiProgram.exchange(-1,std::memory_order_acq_rel);
            // v32.4 MIDI Program Change: program n -> slot n mod 16 (channel filter: MidiInput.cpp).
            const int pc=engine.takeProgramChange();
            if(pc>=0)requested=pc%kProgramSlots;
            if(requested>=0 && requested<kProgramSlots){
                std::lock_guard<std::mutex> lock(dataMutex);
                if(requested>=int(userPrograms.size()) || isEmptyProgram(userPrograms[requested])){
                    // v56: an empty slot keeps the current sound (nothing to recall).
                    std::cout<<"[PROGRAM] "<<(pc>=0?"Program Change ":"Pad ")<<(requested+1)<<": slot vacio, se mantiene el sonido\n";
                    continue;
                }
                activeProgramSlot=requested;
                const auto& prog=userPrograms[requested];
                currentProgramName=prog.value("name",std::string("Program"));
                initializedEditBuffer=false;
                applyProgramJson(prog);
                std::cout<<"[PROGRAM] "<<(pc>=0?"Program Change ":"Pad ")<<(requested+1)<<": "<<currentProgramName<<"\n";
            }
            // Reclaim banks from finished/retired voices away from ASIO callback.
            engine.collectRetiredInstruments();
            std::this_thread::sleep_for(std::chrono::milliseconds(12));
        }
    });
    // v32.4 maintenance worker: MIDI hot-plug (also with no browser open), audio watchdog,
    // session autosave and the sample-RAM budget. Never on the audio or MIDI threads.
    maintenanceWorker_=std::thread([this]{
        while(servicesRunning_.load(std::memory_order_acquire)){
            maintenanceTick();
            for(int i=0;i<10 && servicesRunning_.load(std::memory_order_acquire);++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    });
    hub->start();
    listenOk_=true;
    if(port<=0){
        // Plug-in: any free loopback port (several instances may run at once).
        servicePort_=svr.bind_to_any_port(bindAddress);
        if(servicePort_<=0){ listenOk_=false; return false; }
        serverThread_=std::thread([this]{ listenOk_=svr.listen_after_bind(); });
    }else{
        servicePort_=port;
        serverThread_=std::thread([this,bindAddress,port]{ listenOk_=svr.listen(bindAddress,port); });
    }
    for(int i=0;i<200 && !svr.is_running() && listenOk_.load();++i)std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return svr.is_running();
}

void StageApp::stopServices() {
    if(!servicesRunning_.load()) return;
    httpStopping_=true;
    svr.stop();
    if(serverThread_.joinable())serverThread_.join();
    hub->stop();
    servicesRunning_.store(false);
    if(programWorker_.joinable())programWorker_.join();
    if(maintenanceWorker_.joinable())maintenanceWorker_.join();
    if(!options_.plugin) autosaveSessionIfNeeded(true);
    engine.collectRetiredInstruments();
}

std::string StageApp::consoleUrl() const {
    return "http://127.0.0.1:"+std::to_string(servicePort_)+"/?k="+sessionToken;
}

int StageApp::run() {
    bootStep("Iniciando servidor HTTP 8080");
    lanActive=httpLanAccess||lanSetting;
    httpBindAddress=lanActive?"0.0.0.0":"127.0.0.1";
    if(uiMode==UiMode::Window && !nativeWindowAvailable()){uiMode=UiMode::Browser;webAccessForced=true;}
    std::cout << "[GUI] HTTP en " << httpBindAddress << ":8080 · "
              << (lanActive ? "red local activada" : "solo este equipo")
              << " · acceso desde navegador " << (webAllowed() ? "permitido" : "desactivado (solo la ventana de la app)") << "\n";
    // The server runs on its own thread; this (main) thread owns the window and its message loop.
    const bool listening=startServices(httpBindAddress,8080);
    if(!listening){
        listenOk_=false;
#if defined(_WIN32)
        splash::close();
        if(uiMode==UiMode::Window)
            MessageBoxW(nullptr,L"No se pudo abrir el puerto 8080.\n\nProbablemente Sonus Live Stage ya está abierto en este equipo.",
                        L"Sonus Live Stage",MB_OK|MB_ICONWARNING);
#endif
    }else if(uiMode==UiMode::Window){
        std::string error;
        bootStep("Abriendo la ventana de Sonus Live Stage");
        const bool windowRan=runNativeWindow(consoleUrl(),windowState,error);
        splash::close();                           // normally closed already, when the console painted
        if(windowRan){
            std::cout<<"[GUI] Ventana cerrada: deteniendo el servidor\n";
            saveSystemSettings();                       // window size / position / full screen
            httpStopping_=true;
            svr.stop();
        }else{
            // No WebView2 runtime: fall back to the browser (it needs web access this session).
            std::cerr<<"[GUI] Ventana nativa no disponible ("<<error<<"): abriendo el navegador\n";
            webAccessForced=true;
#if defined(_WIN32)
            std::system("start http://localhost:8080");
#elif defined(__APPLE__)
            std::system("open http://localhost:8080");
#endif
        }
        if(serverThread_.joinable())serverThread_.join();
    }else{
        splash::close();
        std::cout<<"[GUI] Sonus Live Stage: http://localhost:8080\n";
#if defined(_WIN32)
        if(uiMode==UiMode::Browser)std::system("start http://localhost:8080");
#elif defined(__APPLE__)
        if(uiMode==UiMode::Browser)std::system("open http://localhost:8080");
#endif
        if(serverThread_.joinable())serverThread_.join();
    }
    const bool ok=listenOk_.load();
    stopServices();
    { std::error_code ec; fs::remove(sessionDir/"running.lock",ec); }   // clean exit
    if(!ok) {
        bootStep("ERROR: no se pudo escuchar el puerto HTTP 8080 (¿ya ocupado?)");
        return 5;
    }
    bootStep("Servidor detenido");
    return 0;
}

json StageApp::captureState() {
    std::lock_guard<std::mutex> lock(dataMutex);
    return {{"version", 1}, {"activeSlot", activeProgramSlot}, {"programName", currentProgramName},
            {"program", captureProgramJson(activeProgramSlot, currentProgramName)}};
}

std::string StageApp::programSlotName(int slot) {
    std::lock_guard<std::mutex> lock(dataMutex);
    if(slot<0 || slot>=kProgramSlots || !userPrograms.is_array() || slot>=int(userPrograms.size())) return "Program "+std::to_string(slot+1);
    if(isEmptyProgram(userPrograms[slot])) return std::to_string(slot+1)+" (vacio)";
    return userPrograms[slot].value("name",std::string("Program ")+std::to_string(slot+1));
}

void StageApp::restoreState(const json& state) {
    if(!state.is_object() || !state.contains("program") || !state["program"].is_object()) return;
    std::lock_guard<std::mutex> lock(dataMutex);
    activeProgramSlot=std::clamp(state.value("activeSlot",0),0,kProgramSlots-1);
    currentProgramName=state.value("programName",std::string("Program"));
    initializedEditBuffer=false;
    applyProgramJson(state["program"]);
    paramRevCounter.fetch_add(1);
}

// ---------------------------------------------------------------- library

std::string StageApp::canonicalSamplePath(const std::string& str){
    std::error_code ec;const auto path=fs::weakly_canonical(str,ec);
    return ec?std::string{}:path.generic_string();
}

// Only a snapshot is held during directory scans: never lock the audio engine.
std::vector<LibraryEntry> StageApp::registeredEntries(bool includeLegacy){
    json snapshot;
    {std::lock_guard<std::mutex> lock(sampleLibraryMutex);snapshot=sampleLibraryConfig;}
    std::vector<LibraryEntry> result;
    std::set<std::string> seen;
    auto append=[&](const LibraryEntry& entry){
        const auto key=canonicalSamplePath(entry.path);
        if(!key.empty()&&seen.insert(key).second)result.push_back(entry);
    };
    auto scan=[&](const std::string& root){
        if(root.empty())return;
        for(const auto& entry:BankLoader::scanLibraryDirectory(root))append(entry);
    };
    if(includeLegacy)scan(libraryRootDir);
    for(const auto& r:snapshot.value("roots",json::array()))if(r.is_string())scan(r.get<std::string>());
    for(const auto& f:snapshot.value("files",json::array()))if(f.is_string()){
        const fs::path path=f.get<std::string>();
        if(!fs::is_regular_file(path))continue;
        for(const auto& entry:BankLoader::scanLibraryDirectory(path.parent_path().string()))
            if(canonicalSamplePath(entry.path)==canonicalSamplePath(path.string()))append(entry);
    }
    return result;
}

// Persistent metadata index: a rescan is explicit, and changes to the
// registered sources invalidate the signature. The legacy piano browser
// deliberately continues to scan its existing directory when requested.
json StageApp::libraryIndexItems(bool force){
    json config;{std::lock_guard<std::mutex> lock(sampleLibraryMutex);config=sampleLibraryConfig;}
    const std::string signature=libraryRootDir+"|"+config["roots"].dump()+"|"+config["files"].dump();
    {std::lock_guard<std::mutex> lock(libraryIndexMutex);
     if(!force&&indexedSignature==signature&&indexedItems.is_array())return indexedItems;
    }
    json found=json::array();
    for(const auto& item:registeredEntries(true))
        found.push_back({{"name",item.name},{"path",item.path},{"ext",item.extension},
            {"group",item.instrumentGroup},{"sizeBytes",item.sizeBytes}});
    if(saveJsonAtomic(libraryIndexFile,json{{"version",1},{"signature",signature},{"items",found}})){
        std::lock_guard<std::mutex> lock(libraryIndexMutex);
        indexedItems=found;indexedSignature=signature;
    }
    return found;
}

json StageApp::libraryProgressJson(){
    const auto state=sampleLibraryWorker.progress();
    return json{{"running",state.running},{"cancelled",state.cancelled},
        {"total",state.total},{"done",state.done},{"failed",state.failed},
        {"skipped",state.skipped},{"current",state.current},{"lastError",state.error}};
}

// ---------------------------------------------------- v36 PCM cache storage

namespace {
std::string lowerExt(const fs::path& p){
    auto e=p.extension().string();
    std::transform(e.begin(),e.end(),e.begin(),[](unsigned char c){return char(std::tolower(c));});
    return e;
}
// Formats with a disk cache. SF2 is read directly (memory-mapped) since v35.
bool cacheableSample(const fs::path& p){
    const auto e=lowerExt(p);
    return e==".npno"||e==".nsp"||e==".nsmp"||e==".nsmp3"||e==".nsmp4"||e==".sfz";
}
}

std::vector<std::string> StageApp::cacheSourcesInUse(bool fresh){
    std::vector<std::string> out;std::set<std::string> seen;
    auto add=[&](const fs::path& p){
        if(p.empty()||!cacheableSample(p))return;
        std::error_code ec;
        if(!fs::is_regular_file(p,ec)||ec)return;
        const auto key=canonicalSamplePath(p.string());
        if(!key.empty()&&seen.insert(key).second)out.push_back(key);
    };
    if(fresh){for(const auto& e:registeredEntries(true))add(e.path);}
    else for(const auto& e:libraryIndexItems(false))if(e.is_object())add(e.value("path",std::string{}));
    json programs,sounds;std::vector<std::string> loaded;
    {std::lock_guard<std::mutex> lock(dataMutex);
     programs=userPrograms;sounds=soundLibrary;
     for(int i=0;i<PIANO_LAYER_COUNT;++i)if(auto inst=engine.getLayerInstrument(i))loaded.push_back(inst->sourcePath);}
    const json performances=readPianoPerformances();
    // Any string that names a cacheable sample, wherever the program format keeps it
    // (layer sources, Sound patches, legacy fields). Saved paths from another computer or
    // a moved folder resolve exactly like a program recall does.
    std::function<void(const json&)> walk=[&](const json& j){
        if(j.is_string()){
            const auto& s=j.get_ref<const std::string&>();
            if(s.size()<1024&&cacheableSample(fs::path(s)))add(resolveSavedSamplePath(fs::path(s)));
        }else if(j.is_structured())for(const auto& v:j)walk(v);
    };
    walk(programs);walk(sounds);walk(performances);
    for(const auto& p:loaded)add(fs::path(p));
    return out;
}

std::set<std::string> StageApp::cacheFileNames(const std::vector<std::string>& sources){
    std::set<std::string> names;
    for(const auto& s:sources){
        const auto e=lowerExt(s);
        if(e==".npno"||e==".nsp")names.insert(BankLoader::npnoCachePath(s).filename().string());
        else if(DecodedSampleCache::supports(s))names.insert(DecodedSampleCache::cachePath(s,-1).filename().string());
    }
    return names;
}

json StageApp::cacheUsageJson(const DecodedSampleCache::Usage& u){
    return json{{"dir",DecodedSampleCache::directory().string()},
        {"files",u.files},{"bytes",u.bytes},{"usedFiles",u.usedFiles},{"usedBytes",u.usedBytes},
        {"unusedFiles",u.unusedFiles},{"unusedBytes",u.unusedBytes},
        {"tempFiles",u.tempFiles},{"tempBytes",u.tempBytes},
        {"removedFiles",u.removedFiles},{"removedBytes",u.removedBytes},{"busyFiles",u.busyFiles},
        {"freeBytes",u.freeBytes}};
}

// ------------------------------------------------- programs / control maps

// v28.2.1: the five sample layers may reference five different Sounds.
// Legacy module-level soundRefs.piano remains readable and intact.
void StageApp::ensurePianoSoundRefs(){
    if(!selectedSoundRefs.is_object())selectedSoundRefs=json::object();
    if(!selectedSoundRefs.contains("pianoLayers")||!selectedSoundRefs["pianoLayers"].is_array())
        selectedSoundRefs["pianoLayers"]=json::array({nullptr,nullptr,nullptr,nullptr,nullptr});
    while(selectedSoundRefs["pianoLayers"].size()<PIANO_LAYER_COUNT)
        selectedSoundRefs["pianoLayers"].push_back(nullptr);
}

// ------------------------------------------------- v35 Sound model repair
// A Sound is a sample + its settings and has no layer; Programs and Performances hold a
// copy of each layer plus a reference to the Sound it came from. Runs at start-up:
//  1. drop "savedLayer" from every Sound;
//  2. re-validate each Program / Performance layer reference: a reference to a missing
//     Sound, to a pre-v28.2 five-layer snapshot, or to a Sound of another sample is
//     replaced by the default Sound of the layer's sample (or cleared);
//  3. records which layers differ from their Sound (VARIACIÓN) where that was not stored.
// Only references and flags change; every layer's own audio settings are left intact.
// Each rewritten file is first copied to "<file>.before-v35.bak" (once).
namespace {
bool sameConfigValue(const json& a,const json& b){
    if(a.is_number()&&b.is_number())return std::fabs(a.get<double>()-b.get<double>())<=1e-4*std::max(1.0,std::fabs(b.get<double>()));
    if(a.is_object()&&b.is_object()){
        for(auto it=b.begin();it!=b.end();++it)if(!a.contains(it.key())||!sameConfigValue(a[it.key()],it.value()))return false;
        return true;
    }
    if(a.is_array()&&b.is_array()){
        if(a.size()!=b.size())return false;
        for(size_t i=0;i<a.size();++i)if(!sameConfigValue(a[i],b[i]))return false;
        return true;
    }
    return a==b;
}
void backupOnce(const fs::path& file){
    std::error_code ec;
    const fs::path backup=file.string()+".before-v35.bak";
    if(fs::is_regular_file(file,ec)&&!fs::exists(backup,ec))fs::copy_file(file,backup,ec);
}
}

// v40: the factory bank was rebuilt from scratch (128 new presets). Everything the user keyed
// by an old factory number is moved out of the way once, so nothing lands on a new preset:
//  - edited factory slots (factory_overrides.json) become user presets "<name> (v38)";
//  - favourites / hidden flags of old factory numbers are dropped (file backed up first);
//  - tags, categories and usage of "synth:f:<id>" in browser_meta.json are dropped;
//  - Programs and the session autosave that played a factory patch keep their sound (the
//    params are stored in full) and now show its old name (presets/synth/factory_v38_names.json).
// The new overrides file carries "bank": kFactoryBank, so this runs only once.
void StageApp::migrateFactoryBankV40(){
    std::error_code ec;
    const fs::path overrides=factoryOverridesPath;
    json current=json::object();
    if(fs::is_regular_file(overrides,ec))try{std::ifstream in(overrides);current=json::parse(in);}catch(...){current=json::object();}
    if(current.is_object()&&current.value("bank",std::string{})==kFactoryBank)return;
    auto backup=[&](const fs::path& file){
        const fs::path copy=file.string()+".before-v40.bak";
        if(fs::is_regular_file(file,ec)&&!fs::exists(copy,ec))fs::copy_file(file,copy,ec);
    };
    // 1) Edited factory slots -> user presets.
    if(current.is_object()&&current.contains("overrides")&&current["overrides"].is_object()&&!current["overrides"].empty()){
        backup(overrides);
        json presets=loadPresetsFile(synthPresetsPath);
        if(!presets.is_array())presets=json::array();
        auto taken=[&](const std::string& n){
            return std::any_of(presets.begin(),presets.end(),[&](const json& item){return item.is_object()&&item.value("name",std::string{})==n;});
        };
        int moved=0;
        for(auto it=current["overrides"].begin();it!=current["overrides"].end();++it){
            if(!it.value().is_object()||!it.value().contains("params"))continue;
            const std::string base=it.value().value("name",std::string("Preset ")+it.key())+" (v38)";
            std::string name=base;
            for(int n=2;taken(name);++n)name=base+" "+std::to_string(n);
            presets.push_back({{"name",name},{"favorite",false},{"params",it.value()["params"]}});
            ++moved;
        }
        if(moved>0){
            backup(synthPresetsPath);
            if(saveJsonAtomic(synthPresetsPath,presets))
                std::cout<<"[FACTORY] v40: "<<moved<<" preset(s) de fabrica editados pasan a presets de usuario\n";
            else std::cerr<<"[FACTORY] v40: no se pudieron guardar los presets de usuario\n";
        }
    }else if(fs::is_regular_file(overrides,ec))backup(overrides);
    // 2) Browser metadata of the old factory numbers.
    const fs::path metaFile=stageUserDataDir()/"browser_meta.json";
    if(fs::is_regular_file(metaFile,ec))try{
        std::ifstream in(metaFile);json meta=json::parse(in);in.close();
        bool changed=false;
        for(const char* group:{"items","usage"}){
            if(!meta.contains(group)||!meta[group].is_object())continue;
            json kept=json::object();
            for(auto it=meta[group].begin();it!=meta[group].end();++it){
                if(it.key().rfind("synth:f:",0)==0){changed=true;continue;}
                kept[it.key()]=it.value();
            }
            meta[group]=kept;
        }
        if(changed){backup(metaFile);saveJsonAtomic(metaFile,meta);}
    }catch(...){}
    // 3) Programs / session: show the old name of the factory patch they play.
    json names=json::object();
    try{
        std::ifstream in(fs::path(findUiDir()).parent_path()/"presets/synth/factory_v38_names.json");
        const json doc=json::parse(in);
        if(doc.is_object()&&doc.contains("names")&&doc["names"].is_object())names=doc["names"];
    }catch(...){}
    auto relabel=[&](json& prog)->bool{
        if(!prog.is_object()||!prog.contains("params")||!prog["params"].is_object())return false;
        const json& params=prog["params"];
        if(!params.value("synthEnabled",false))return false;
        if(!prog.contains("soundRefs")||!prog["soundRefs"].is_object())prog["soundRefs"]=json{{"piano",nullptr},{"synth",nullptr},{"organ",nullptr}};
        auto& refs=prog["soundRefs"];
        if(refs.contains("synthPreset")&&!refs["synthPreset"].is_null())return false;
        const int id=params.value("synthPresetId",0);
        const std::string key=std::to_string(id);
        const std::string name=names.contains(key)&&names[key].is_string()?names[key].get<std::string>():"Patch "+key;
        refs["synthPreset"]=json{{"name",name},{"kind","BANCO V38"}};
        return true;
    };
    bool programsChanged=false;
    if(userPrograms.is_array())for(auto& prog:userPrograms)programsChanged=relabel(prog)||programsChanged;
    if(programsChanged){
        backup(programsFilePath);
        if(!saveJsonAtomic(programsFilePath,userPrograms))std::cerr<<"[FACTORY] v40: no se pudo actualizar programs.json\n";
    }
    for(const char* file:{"autosave.json","recovery.json"}){
        const fs::path session=stageUserDataDir()/"session"/file;
        if(!fs::is_regular_file(session,ec))continue;
        try{
            std::ifstream in(session);json saved=json::parse(in);in.close();
            if(saved.is_object()&&saved.contains("program")&&relabel(saved["program"]))saveJsonAtomic(session,saved);
        }catch(...){}
    }
    // 4) A fresh overrides file for the new bank (also the "done" marker).
    fs::create_directories(overrides.parent_path(),ec);
    if(!saveJsonAtomic(overrides,json{{"bank",kFactoryBank},{"overrides",json::object()},{"favorites",json::array()},{"hidden",json::array()}}))
        std::cerr<<"[FACTORY] v40: no se pudo crear factory_overrides.json\n";
}

void StageApp::migrateSoundsV35(){
    if(!soundLibrary.is_object()||!soundLibrary.contains("sounds")||!soundLibrary["sounds"].is_array())return;
    auto& sounds=soundLibrary["sounds"];
    bool soundsChanged=false;
    for(auto& s:sounds)if(s.is_object()&&s.contains("savedLayer")){s.erase("savedLayer");soundsChanged=true;}
    if(soundsChanged){
        backupOnce(soundsFilePath);
        if(!saveJsonAtomic(soundsFilePath,soundLibrary))std::cerr<<"[SOUNDS] v35: no se pudo actualizar sounds_v2.json\n";
    }
    auto findSound=[&](const json& id)->const json*{
        if(!id.is_string())return nullptr;
        for(const auto& s:sounds)if(s.is_object()&&s.value("id",std::string{})==id.get<std::string>())return &s;
        return nullptr;
    };
    // layerRefs: 5 ids (or null); sources: 5 {sourcePath, sf2Preset}; configs: 5 sampleConfig.
    auto repair=[&](json& layerRefs,const json& sources,const json& configs,json& edited,bool computeEdited)->bool{
        bool changed=false;
        if(!layerRefs.is_array())layerRefs=json::array();
        while(layerRefs.size()<PIANO_LAYER_COUNT){layerRefs.push_back(nullptr);changed=true;}
        json flags=json::array();
        for(int l=0;l<PIANO_LAYER_COUNT;++l){
            const json src=sources.is_array()&&l<int(sources.size())&&sources[l].is_object()?sources[l]:json::object();
            const auto path=src.value("sourcePath",std::string{});
            const int preset=src.value("sf2Preset",-1);
            const json* sound=findSound(layerRefs[l]);
            const bool valid=sound&&!path.empty()&&sound->value("scope",std::string{})=="layer"&&
                sourceMatchesSound(*sound,fs::path(path),preset);
            if(!valid){
                const json* repaired=path.empty()?nullptr:findDefaultSoundForSource(fs::path(path),preset);
                const json next=repaired?json(repaired->value("id",std::string{})):json(nullptr);
                if(layerRefs[l]!=next){layerRefs[l]=next;changed=true;}
                sound=repaired;
            }
            bool isEdited=false;
            if(sound&&configs.is_array()&&l<int(configs.size())){
                const auto& own=configs[l];
                const auto& ref=(*sound)["patch"].value("sampleConfig",json::object());
                isEdited=!sameConfigValue(own,ref);
            }
            flags.push_back(isEdited);
        }
        if(computeEdited){edited=flags;changed=true;}
        return changed;
    };

    bool programsChanged=false;
    if(userPrograms.is_array())for(auto& prog:userPrograms){
        if(!prog.is_object())continue;
        if(!prog.contains("soundRefs")||!prog["soundRefs"].is_object())continue;
        auto& refs=prog["soundRefs"];
        bool changed=false;
        // Legacy module-level piano reference: the five layers are already in the program;
        // resolve each layer to its own Sound instead.
        if(refs.contains("piano")&&!refs["piano"].is_null()){refs["piano"]=nullptr;changed=true;}
        json configs=prog.contains("params")&&prog["params"].is_object()?prog["params"].value("pianoSampleConfig",json::array()):json::array();
        const bool hasFlags=prog.contains("soundEdited")&&prog["soundEdited"].is_array();
        json flags=hasFlags?prog["soundEdited"]:json::array();
        if(!refs.contains("pianoLayers"))refs["pianoLayers"]=json::array();
        changed|=repair(refs["pianoLayers"],prog.value("pianoLayers",json::array()),configs,flags,!hasFlags);
        if(!hasFlags)prog["soundEdited"]=flags;
        programsChanged|=changed;
    }
    if(programsChanged){
        backupOnce(programsFilePath);
        if(!saveJsonAtomic(programsFilePath,userPrograms))std::cerr<<"[SOUNDS] v35: no se pudo actualizar programs.json\n";
    }

    json perfs=readPianoPerformances();
    bool perfsChanged=false;
    for(auto& perf:perfs){
        if(!perf.is_object()||!perf.contains("patch")||!perf["patch"].is_object())continue;
        auto& patch=perf["patch"];
        const bool hasFlags=patch.contains("soundEdited")&&patch["soundEdited"].is_array();
        json flags=hasFlags?patch["soundEdited"]:json::array();
        if(!perf.contains("soundRefs"))perf["soundRefs"]=json::array();
        bool changed=repair(perf["soundRefs"],patch.value("pianoSources",json::array()),
                            patch.value("pianoSampleConfig",json::array()),flags,!hasFlags);
        if(!hasFlags)patch["soundEdited"]=flags;
        perfsChanged|=changed;
    }
    if(perfsChanged){
        backupOnce(pianoPerformancesPath);
        if(!saveJsonAtomic(pianoPerformancesPath,perfs))std::cerr<<"[SOUNDS] v35: no se pudo actualizar piano_performances.json\n";
    }
    if(soundsChanged||programsChanged||perfsChanged)
        std::cout<<"[SOUNDS] v35: sonidos sin capa fija; referencias de programas y performances verificadas.\n";
}

// ------------------------------------------------- v35 Shimmer Atmosphere v5
// The v1–v4 shimmer engines are retired. Their settings do not translate to v5, so any
// stored shimmer slot (REVERB slot, model SHIMMER, version < 5) becomes an EMPTY slot and
// the user configures the new shimmer again. Loading already does this in memory
// (ParamSerialization); this pass also removes them from the files once.
namespace {
bool stripOldShimmerSlots(json& node){
    bool changed=false;
    if(node.is_object()){
        if(node.contains("slots")&&node["slots"].is_array()){
            for(auto& slot:node["slots"]){
                if(!slot.is_object()||slot.value("type",0)!=6)continue;
                const auto& p=slot.value("params",json::array());
                const bool shimmer=p.is_array()&&p.size()>5&&p[5].is_number()&&int(p[5].get<float>()*3.999f)==3;
                if(!shimmer||slot.value("version",1)>=SHIMMER_ENGINE_VERSION)continue;
                const StudioSlotConfig empty{};
                slot={{"type",0},{"version",1},{"enabled",false},
                      {"params",std::vector<float>(empty.p.begin(),empty.p.end())}};
                changed=true;
            }
        }
        for(auto it=node.begin();it!=node.end();++it)changed|=stripOldShimmerSlots(it.value());
    }else if(node.is_array()){
        for(auto& item:node)changed|=stripOldShimmerSlots(item);
    }
    return changed;
}
}

void StageApp::retireOldShimmersV35(){
    std::vector<fs::path> files={fs::path(programsFilePath),fs::path(pianoPerformancesPath)};
    for(const char* module:{"piano","synth","organ"})files.emplace_back(stageUserPresetFile(module));
    std::error_code ec;
    const auto presetDir=stageUserDataDir()/"presets";
    if(fs::is_directory(presetDir,ec))
        for(fs::recursive_directory_iterator it(presetDir,fs::directory_options::skip_permission_denied,ec),end;it!=end;it.increment(ec)){
            if(ec)break;
            if(it->is_regular_file(ec)&&it->path().extension()==".json")files.push_back(it->path());
        }
    std::sort(files.begin(),files.end());files.erase(std::unique(files.begin(),files.end()),files.end());
    int cleaned=0;
    for(const auto& file:files){
        if(!fs::is_regular_file(file,ec))continue;
        json data;
        try{std::ifstream in(file);data=json::parse(in);}catch(...){continue;}
        if(!stripOldShimmerSlots(data))continue;
        const fs::path backup=file.string()+".before-shimmer-v5.bak";
        if(!fs::exists(backup,ec))fs::copy_file(file,backup,ec);
        if(saveJsonAtomic(file,data))++cleaned;
        else std::cerr<<"[FX] No se pudo actualizar "<<file.filename().string()<<"\n";
    }
    if(userPrograms.is_array()&&stripOldShimmerSlots(userPrograms)){}   // keep the in-memory bank in sync
    if(cleaned)std::cout<<"[FX] Shimmer v5: se quitaron los shimmer antiguos de "<<cleaned<<" archivo(s); configúralos de nuevo.\n";
}

// v31 mappings ----------------------------------------------------------------
namespace {
bool isStudioSlotParam(const json& entry){
    return entry.is_object() && entry.value("paramId",std::string{}).rfind("studioSlot",0)==0;
}
json onlyStudioSlots(const json& arr,bool keep){
    json out=json::array();
    if(arr.is_array())for(const auto& e:arr)if(isStudioSlotParam(e)==keep)out.push_back(e);
    return out;
}
}

void StageApp::loadControlMappings(){
    auto& mappings=engine.getMappings();
    auto& registry=engine.getRegistry();
    json cfg=json::object();
    if(fs::exists(mappingsFilePath)){
        try{std::ifstream f(mappingsFilePath);cfg=json::parse(f);}
        catch(...){std::cerr<<"[CONTROLS] Mappings invalidos: se usan ajustes por defecto\n";cfg=json::object();}
    }
    const int version=cfg.value("version",0);
    if(version>=3){
        mappings.replaceScope(MapScope::System,-1,cfg.value("system",json::array()));
    }else{
        // v2 → v3: every global binding becomes an explicit SYSTEM mapping. The
        // controls the MIDI callback used to apply implicitly (CC 7 volume, CC 10 pan,
        // CC 74 / 71 cutoff / resonance) are added unless their CC was mapped.
        const json legacyMidi=onlyStudioSlots(cfg.value("midi",json::array()),false);
        json system=ControlMappings::migrateLegacyMidi(legacyMidi,registry,MapScope::System,-1);
        for(const auto& route:ControlMappings::migrateLegacyOsc(onlyStudioSlots(cfg.value("osc",json::array()),false),registry,MapScope::System,-1))
            system.push_back(route);
        const std::pair<int,const char*> implicit[]={{7,"volume"},{10,"pan"},{74,"cutoff"},{71,"resonance"}};
        for(const auto& [cc,param]:implicit){
            const bool ccUsed=std::any_of(legacyMidi.begin(),legacyMidi.end(),[cc=cc](const json& b){return b.value("cc",-1)==cc;});
            const bool paramUsed=std::any_of(system.begin(),system.end(),[param=param](const json& a){return a.value("paramId",std::string{})==param;});
            if(!ccUsed&&!paramUsed&&registry.hasParam(param))
                system.push_back({{"paramId",param},{"scope","system"},{"midi",{{"type","cc"},{"channel",0},{"number",cc}}}});
        }
        mappings.replaceScope(MapScope::System,-1,system);
        if(fs::exists(mappingsFilePath)){
            std::error_code ec;
            const auto backup=fs::path(mappingsFilePath).parent_path()/"control_mappings.v2-backup.json";
            fs::copy_file(mappingsFilePath,backup,fs::copy_options::skip_existing,ec);
            std::cout<<"[CONTROLS] Mapeos migrados a v3 (copia de seguridad: "<<backup.string()<<")\n";
        }
        persistControlMaps();
    }
    const int storedPort=cfg.value("port",9000);
    if(SonusDSP::Edition::kCanMap&&storedPort>=1024&&storedPort<=65535&&storedPort!=9000)oscMapper.startOscServer(storedPort);
}

bool StageApp::persistControlMaps(){
    return saveJsonAtomic(mappingsFilePath,json{
        {"version",3},{"system",engine.getMappings().exportScope(MapScope::System)},{"port",oscMapper.getOscPort()}});
}

void StageApp::syncMappingValues(){
    engine.getMappings().syncValues(serializeParams(engine.getCurrentParams()));
}

void StageApp::markParamEdited(const std::string& id){
    if(id=="synthPresetId")return;   // selecting a preset is a load, not an edit
    editEpoch.fetch_add(1,std::memory_order_relaxed);
    const int module=parameterModule(id);
    if(module>=0)moduleDirty[size_t(module)].store(true);
    const int layer=soundLayerOfParam(id);
    if(layer>=0)soundDirty[size_t(layer)].store(true);
}

json StageApp::retargetSoundMappings(const json& mappings,int layer){
    json out=json::array();
    if(mappings.is_array())for(auto item:mappings){
        if(!item.is_object())continue;
        item["paramId"]=retargetSoundParam(item.value("paramId",std::string{}),layer);
        item["layer"]=layer;
        out.push_back(item);
    }
    return out;
}

json StageApp::programMappingsJson(){
    auto& m=engine.getMappings();
    json sounds=json::array();
    for(int l=0;l<PIANO_LAYER_COUNT;++l)sounds.push_back(m.exportScope(MapScope::Sound,l));
    return {{"version",3},{"program",m.exportScope(MapScope::Program)},
            {"modules",json::array({m.exportScope(MapScope::Module,0),m.exportScope(MapScope::Module,1),m.exportScope(MapScope::Module,2)})},
            {"sounds",sounds}};
}

void StageApp::restoreProgramMappings(const json& program){
    auto& m=engine.getMappings();
    if(program.is_object() && program.contains("mappings") && program["mappings"].is_object()){
        const auto& saved=program["mappings"];
        m.replaceScope(MapScope::Program,-1,saved.value("program",json::array()));
        const json modules=saved.value("modules",json::array());
        for(int i=0;i<3;++i)
            m.replaceScope(MapScope::Module,i,modules.is_array() && i<int(modules.size())?modules[size_t(i)]:json::array());
        const json sounds=saved.value("sounds",json::array());
        for(int l=0;l<PIANO_LAYER_COUNT;++l)
            m.replaceScope(MapScope::Sound,l,sounds.is_array() && l<int(sounds.size())?sounds[size_t(l)]:json::array());
        return;
    }
    // Legacy program: only its Studio FX slot mappings were program-specific.
    json program_=json::array();
    if(program.is_object()){
        auto& registry=engine.getRegistry();
        program_=ControlMappings::migrateLegacyMidi(onlyStudioSlots(program.value("midiFxSlotMappings",json::array()),true),registry,MapScope::Program,-1);
        for(const auto& r:ControlMappings::migrateLegacyOsc(onlyStudioSlots(program.value("oscFxSlotRoutes",json::array()),true),registry,MapScope::Program,-1))
            program_.push_back(r);
    }
    m.replaceScope(MapScope::Program,-1,program_);
    for(int i=0;i<3;++i)m.replaceScope(MapScope::Module,i,json::array());
    for(int l=0;l<PIANO_LAYER_COUNT;++l)m.replaceScope(MapScope::Sound,l,json::array());
}

void StageApp::serveHtmlPage(const std::string& file, httplib::Response& res) {
    std::ifstream f(findUiFile(file), std::ios::binary);
    if (!f) {
        res.status = 404;
        res.set_content("<h1>Error: No se encontro " + file + "</h1>", "text/html; charset=utf-8");
        return;
    }
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    res.set_content(content, "text/html; charset=utf-8");
}

// ---------------------------------------------------------------- v32.4 live / studio safety

void StageApp::maintenanceTick(){
    if(hw) hw->poll();
    compileMidiRoutes();                              // v33: ports that appeared since the last tick
    if(!options_.plugin) autosaveSessionIfNeeded(false);
    // A5: release instruments no layer / program / setlist uses once the sample RAM
    // budget is exceeded (least recently used first). Live sets stay in RAM.
    instPool.trimUnused(sampleMemoryBudgetMB);
}

// v40: moves a session file to session/recovery-archive/recovery-<date>.json (rename, or copy +
// remove across volumes). Returns false (and the reason) without touching the source on failure.
bool StageApp::archiveSessionFile(const fs::path& file, std::string& error){
    std::error_code ec;
    const fs::path dir=sessionDir/"recovery-archive";
    fs::create_directories(dir,ec);
    if(ec){ error=ec.message(); return false; }
    const std::time_t t=std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm,&t);
#else
    localtime_r(&t,&tm);
#endif
    char stamp[32]; std::strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",&tm);
    fs::path target=dir/("recovery-"+std::string(stamp)+".json");
    for(int n=2; fs::exists(target,ec) && n<1000; ++n) target=dir/("recovery-"+std::string(stamp)+"-"+std::to_string(n)+".json");
    ec.clear(); fs::rename(file,target,ec);
    if(!ec) return true;
    ec.clear();
    if(!fs::copy_file(file,target,ec) || ec){ error=ec ? ec.message() : "copia fallida"; return false; }
    fs::remove(file,ec);
    if(ec){ error="copiado a "+target.string()+" pero no se pudo quitar el original: "+ec.message(); return false; }
    return true;
}

json StageApp::readRecoveryInfo(){
    std::ifstream in(sessionDir/"recovery.json");
    if(!in) return nullptr;
    const json saved=json::parse(in,nullptr,false);
    if(!saved.is_object() || !saved.contains("program")) return nullptr;
    return json{{"savedAt",saved.value("savedAt",std::string())},{"programName",saved.value("programName",std::string())}};
}

void StageApp::autosaveSessionIfNeeded(bool force){
    if(!SonusDSP::Edition::kCanSave) return;   // demo: nothing persists between sessions
    if(autosaveBlocked) return;                 // v40: would overwrite the crashed session's only copy
    const uint64_t rev=paramRevCounter.load(), epoch=editEpoch.load();
    if(rev==autosaveRev && epoch==autosaveEpoch) return;
    const auto now=std::chrono::steady_clock::now();
    if(!force && now-lastAutosave<std::chrono::seconds(30)) return;
    std::unique_lock<std::mutex> lock(dataMutex,std::try_to_lock);
    if(!lock.owns_lock()) return;                  // busy (loading): next tick
    const std::time_t t=std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm,&t);
#else
    localtime_r(&t,&tm);
#endif
    char stamp[32]; std::strftime(stamp,sizeof stamp,"%Y-%m-%d %H:%M:%S",&tm);
    const json saved={{"savedAt",stamp},{"programName",currentProgramName},{"activeSlot",activeProgramSlot},
                      {"program",captureProgramJson(activeProgramSlot,currentProgramName)}};
    lock.unlock();
    if(saveJsonAtomic((sessionDir/"autosave.json").string(),saved)){
        autosaveRev=rev; autosaveEpoch=epoch; lastAutosave=now;
    }
}

fs::path StageApp::resolveProgramSample(const std::string& saved, const std::string& filename) const {
    std::error_code ec;
    if(!saved.empty()){
        const auto resolved=resolveSavedSamplePath(fs::path(saved));
        if(fs::is_regular_file(resolved,ec))return resolved;
    }
    if(!filename.empty()){
        const auto inRoot=fs::path(libraryRootDir)/filename;
        if(fs::is_regular_file(inRoot,ec))return inRoot;
        if(auto found=findSampleInSearchRoots(filename);!found.empty())return found;
    }
    return {};
}

void StageApp::refreshSampleSearchRoots(){
    std::vector<fs::path> roots;
    {
        std::lock_guard<std::mutex> guard(sampleLibraryMutex);
        if(sampleLibraryConfig.contains("roots")&&sampleLibraryConfig["roots"].is_array())
            for(const auto& r:sampleLibraryConfig["roots"])if(r.is_string())roots.emplace_back(r.get<std::string>());
        // Folders of individually registered files (their siblings are usually the rest of the set).
        if(sampleLibraryConfig.contains("files")&&sampleLibraryConfig["files"].is_array())
            for(const auto& f:sampleLibraryConfig["files"])if(f.is_string())roots.push_back(fs::path(f.get<std::string>()).parent_path());
    }
    std::error_code ec;
    roots.push_back(fs::absolute(fs::path(libraryRootDir),ec));
    roots.push_back(fs::path(findUiDir()).parent_path()/"samples");     // samples shipped with the app
    roots.push_back(stageUserDataDir()/"samples");
    setSampleSearchRoots(roots);
}

void StageApp::validateSetlist(){
    missingSamples=json::array();
    for(size_t slot=0;slot<std::min<size_t>(kProgramSlots,userPrograms.size());++slot){
        const auto& program=userPrograms[slot];
        if(!program.is_object() || !program.contains("pianoLayers") || !program["pianoLayers"].is_array()) continue;
        for(const auto& layer:program["pianoLayers"]){
            if(!layer.is_object()) continue;
            const std::string saved=layer.value("sourcePath",std::string{}), file=layer.value("fileName",std::string{});
            if(saved.empty() && file.empty()) continue;
            // Same resolution as RECALL: saved path, relocations, LIBRARY folders, file name.
            if(resolveProgramSample(saved,file).empty()){
                missingSamples.push_back({{"slot",int(slot)+1},{"program",program.value("name",std::string())},
                                          {"file",file.empty()?fs::path(saved).filename().string():file}});
            }
        }
    }
    for(const auto& m:missingSamples)
        std::cerr<<"[SETLIST] Program "<<m.value("slot",0)<<" ("<<m.value("program",std::string())<<"): falta "<<m.value("file",std::string())<<"\n";
}

void StageApp::loadSystemSettings(){
    std::ifstream in(stageUserFile("system_settings.json"));
    const json s=json::parse(in,nullptr,false);
    if(!s.is_object()) return;
    engine.setMidiClockSync(s.value("midiClockSync",false));
    engine.setMidiProgramChannel(s.value("midiProgramChannel",0));          // v33 (M1): omni by default
    engine.setMidiAllNotesOffEnabled(s.value("midiAllNotesOff",true));
    if(s.contains("midiRouting")&&s["midiRouting"].is_object()&&s["midiRouting"].value("rules",json()).is_array()){
        std::lock_guard<std::mutex> lock(routingMutex_);
        midiRouting_=s["midiRouting"];                  // sanitised on the next POST; compiled below
    }
    sampleMemoryBudgetMB=std::clamp<uint64_t>(s.value("sampleMemoryBudgetMB",uint64_t(4096)),512,65536);
    webAccess=s.value("webAccess",false);
    lanSetting=s.value("lanAccess",false);
    if(s.contains("window")&&s["window"].is_object()){
        const auto& w=s["window"];
        windowState.x=w.value("x",-1);windowState.y=w.value("y",-1);
        windowState.width=w.value("width",1440);windowState.height=w.value("height",900);
        windowState.maximized=w.value("maximized",true);windowState.fullscreen=w.value("fullscreen",false);
    }
    if(s.contains("osc")&&s["osc"].is_object()){
        const auto& o=s["osc"];
        oscMapper.setDevice(o.value("deviceIp",std::string()),o.value("devicePort",9000),
                            o.value("feedback",false),o.value("onlyFromDevice",false));
    }
}

void StageApp::saveSystemSettings(){
    const auto osc=oscMapper.deviceConfig();
    saveJsonAtomic(stageUserFile("system_settings.json"),
        json{{"midiClockSync",engine.midiClockSync()},{"sampleMemoryBudgetMB",sampleMemoryBudgetMB.load()},
             {"midiProgramChannel",engine.midiProgramChannel()},{"midiAllNotesOff",engine.midiAllNotesOffEnabled()},
             {"midiRouting",[this]{ std::lock_guard<std::mutex> lock(routingMutex_); return midiRouting_; }()},
             {"webAccess",webAccess.load()},{"lanAccess",lanSetting},
             {"window",{{"x",windowState.x},{"y",windowState.y},{"width",windowState.width},{"height",windowState.height},
                        {"maximized",windowState.maximized},{"fullscreen",windowState.fullscreen}}},
             {"osc",{{"deviceIp",osc.deviceIp},{"devicePort",osc.devicePort},{"feedback",osc.feedback},{"onlyFromDevice",osc.onlyFromDevice}}}});
}
