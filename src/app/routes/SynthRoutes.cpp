// Generated from the former monolithic main.cpp: route bodies are unchanged.
#include "app/routes/RouteCommon.h"
#include "app/VitalTable.h"

using namespace SonusDSP;

json StageApp::readOverrideFile(){
    json metadata={{"overrides",json::object()},{"favorites",json::array()},{"hidden",json::array()}};
    std::ifstream in(factoryOverridesPath);
    if(in)try{auto parsed=json::parse(in);if(parsed.is_object()){
        for(auto key:{"overrides","favorites","hidden"})if(parsed.contains(key))metadata[key]=parsed[key];
    }}catch(...){}
    if(!metadata["overrides"].is_object())metadata["overrides"]=json::object();
    for(auto key:{"favorites","hidden"})if(!metadata[key].is_array())metadata[key]=json::array();
    // v40: every save keeps the bank marker (StageApp::migrateFactoryBankV40 runs once).
    metadata["bank"]=kFactoryBank;
    return metadata;
}

json StageApp::factoryState(){
    const auto p = engine.getCurrentParams();
    json layerTimbres = json::array();
    int enabledLayers = 0;
    for (const auto& layer : p.synthLayers) {
        if (layer.enabled) ++enabledLayers;
        layerTimbres.push_back({
            {"enabled", layer.enabled}, {"wave", layer.waveType},
            {"cutoff", layer.cutoffHz}, {"attack", layer.attackSec},
            {"volume", layer.volume}
        });
    }
    return json({
        {"ok", true}, {"build", factoryBuild},
        {"apiVersion", 5}, {"maxFactoryPresets", kFactoryPresetCount},
        {"presetId", p.synthPresetId}, {"synthEnabled", p.synthEnabled},
        {"synthMasterVol", p.synthMasterVol},
        {"enabledLayers", enabledLayers}, {"layerTimbres", layerTimbres},
        {"uiRoot", findUiDir()}
    });
}

void StageApp::registerSynthRoutes() {
    // A deleted factory preset is hidden non-destructively; bundled assets are read-only.
    svr.Get("/api/synth/factory/edits",[this](const httplib::Request&,httplib::Response& res){
        std::lock_guard<std::mutex> lock(dataMutex);
        res.set_content(readOverrideFile().dump(),"application/json");
    });

    svr.Post("/api/synth/factory/save",[this](const httplib::Request& req,httplib::Response& res){
        const auto b=json::parse(req.body,nullptr,false);
        if(!b.is_object()||!b.contains("id")||!b["id"].is_number_integer()||b["id"].get<int>()<1||b["id"].get<int>()>kFactoryPresetCount){
            res.status=400;res.set_content(R"({"ok":false,"error":"ID de fábrica inválido"})","application/json");return;}
        std::lock_guard<std::mutex> lock(dataMutex);
        const int id=b["id"].get<int>();std::string name=b.value("name",std::string("Preset ")+std::to_string(id));
        if(!checkPresetName(name)){res.status=400;res.set_content(R"({"ok":false,"error":"Nombre vacío"})","application/json");return;}
        auto meta=readOverrideFile();
        meta["overrides"][std::to_string(id)]={{"name",name},{"params",modulePatch(1)}};
        if(!saveJsonAtomic(factoryOverridesPath,meta)){res.status=500;res.set_content(R"({"ok":false,"error":"No se pudo guardar el preset"})","application/json");return;}
        selectedSoundRefs["synthPreset"]=nullptr;
        res.set_content(json{{"ok",true},{"metadata",meta}}.dump(),"application/json");
    });

    svr.Post("/api/synth/factory/meta",[this](const httplib::Request& req,httplib::Response& res){
        const auto b=json::parse(req.body,nullptr,false);
        if(!b.is_object()||!b.contains("id")||!b["id"].is_number_integer() ||
           b["id"].get<int>()<1||b["id"].get<int>()>kFactoryPresetCount){res.status=400;res.set_content(R"({"ok":false})","application/json");return;}
        const int id=b["id"].get<int>();const std::string op=b.value("op",std::string());
        if(op!="favorite"&&op!="delete"&&op!="restore"&&op!="reset"){
            res.status=400;res.set_content(R"({"ok":false})","application/json");return;}
        std::lock_guard<std::mutex> lock(dataMutex);
        auto meta=readOverrideFile();const std::string key=std::to_string(id);
        auto toggle=[&](const char* group,bool enable){
            auto& a=meta[group];json next=json::array();
            for(const auto& v:a)if(v!=id)next.push_back(v);
            if(enable)next.push_back(id);a=next;
        };
        if(op=="favorite")toggle("favorites",b.value("favorite",true));
        else if(op=="delete")toggle("hidden",true);
        else if(op=="restore")toggle("hidden",false);
        else {meta["overrides"].erase(key);toggle("hidden",false);}
        if(!saveJsonAtomic(factoryOverridesPath,meta)){res.status=500;res.set_content(R"({"ok":false})","application/json");return;}
        res.set_content(json{{"ok",true},{"metadata",meta}}.dump(),"application/json");
    });

    svr.Get("/api/synth/factory/status", [this](const httplib::Request&, httplib::Response& res) {
        res.set_header("Cache-Control", "no-store, max-age=0");
        res.set_content(factoryState().dump(), "application/json");
    });

    // Factory synth patches are independent from the 8 stored performance programs.
    // One endpoint avoids a two-request race (power ON, then preset selection).
    svr.Post("/api/synth/factory/load", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        if (!body.is_object() || !body.contains("id") || !body["id"].is_number_integer()) {
            res.status = 400;
            res.set_content(json({{"ok",false},{"error","Se requiere un id entero de 1 a "+std::to_string(kFactoryPresetCount)}}).dump(), "application/json");
            return;
        }
        const int id = body["id"].get<int>();
        if (id < 1 || id > kFactoryPresetCount) {
            res.status = 400;
            res.set_content(json({{"ok",false},{"error","Preset fuera de rango (1 a "+std::to_string(kFactoryPresetCount)+")"}}).dump(), "application/json");
            return;
        }
        std::lock_guard<std::mutex> factoryGuard(dataMutex);
        const bool changed = engine.applyParamById("synthPresetId", static_cast<float>(id), false);
        const bool powered = engine.applyParamById("synthEnabled", 1.0f, false);
        // Factory JSON is the editable on-disk source; the built-in algorithm
        // provides a deterministic fallback if a factory file is missing.
        if(changed){
            bool restoredFromDisk=false;
            std::ostringstream fileName;
            fileName<<std::setw(3)<<std::setfill('0')<<id<<".json";
            const fs::path factory=fs::path(findUiDir()).parent_path()/"presets/synth/factory"/fileName.str();
            if(fs::exists(factory))try{
                std::ifstream f(factory);const auto patch=json::parse(f);
                if(patch.is_object() && patch.contains("params") && patch["params"].is_object()){
                    // Same module-scoped path as user presets: also restores FX rack.
                    restoredFromDisk=restoreModulePatch(1,patch["params"]);
                }
            }catch(const std::exception& e){std::cerr<<"[FACTORY] JSON error: "<<e.what()<<"\n";}
            if(!restoredFromDisk){
                engine.setStudioRack(1,StudioRackConfig{});
                engine.getMappings().replaceScope(MapScope::Module,1,json::array());
                moduleDirty[1].store(false);
                syncMappingValues();
            }
            const auto meta=readOverrideFile();
            const auto key=std::to_string(id);
            if(meta["overrides"].contains(key)&&meta["overrides"][key].is_object()){
                restoreModulePatch(1,meta["overrides"][key].value("params",json::object()));
            }
        }
        if (!changed || !powered) {
            res.status = 500;
            res.set_content(R"({"ok":false,"error":"No fue posible activar el sintetizador o cargar el preset"})", "application/json");
            return;
        }
        // A newly selected factory patch replaces any unsaved synth Sound edits.
        selectedSoundRefs["synth"]=nullptr;
        selectedSoundRefs["synthPreset"]=nullptr;   // the displays show the factory name
        paramRevCounter.fetch_add(1);
        const auto params = engine.getCurrentParams();
        const bool active = (params.synthPresetId == id && params.synthEnabled);
        auto diagnostic = factoryState();
        diagnostic["ok"] = active;
        diagnostic["params"] = serializeParams(params);
        const auto meta=readOverrideFile();
        if(meta["overrides"].contains(std::to_string(id)))
            diagnostic["name"]=meta["overrides"][std::to_string(id)].value("name",std::string{});
        res.set_header("Cache-Control", "no-store, max-age=0");
        res.set_content(diagnostic.dump(), "application/json");
    });

    svr.Get("/api/synth/presets", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(dataMutex);
        res.set_content(loadPresetsFile(synthPresetsPath).dump(), "application/json");
    });

    svr.Post("/api/synth/presets/save", [this](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(dataMutex);
        auto body = json::parse(req.body, nullptr, false);
        if(!body.is_object()){res.status=400;res.set_content(R"({"ok":false})","application/json");return;}
        std::string name=body.value("name",std::string{});
        if(!checkPresetName(name)){res.status=400;res.set_content(R"({"ok":false,"error":"Nombre vacío"})","application/json");return;}
        std::string oldName=body.value("originalName",name);
        const bool createNew=body.value("mode",std::string{})=="new";
        json presets = loadPresetsFile(synthPresetsPath);
        const bool collision=std::any_of(presets.begin(),presets.end(),[&](const json& item){
            return item.is_object() && item.value("name",std::string{})==name;
        });
        if(collision&&(createNew||oldName!=name)){
            res.status=409;res.set_content(R"({"ok":false,"error":"Ya existe otro preset con ese nombre"})","application/json");return;
        }
        bool replaced=false;
        if(!createNew)for(auto& item:presets)if(item.is_object()&&item.value("name",std::string{})==oldName){
            const bool favorite=item.value("favorite",false);replaced=true;
            item={{"name",name},{"favorite",favorite},{"params",modulePatch(1)}};break;
        }
        if(!replaced)presets.push_back({{"name",name},{"favorite",false},{"params",modulePatch(1)}});
        const bool ok=saveJsonAtomic(synthPresetsPath,presets);if(!ok)res.status=500;
        else selectedSoundRefs["synthPreset"]=json{{"name",name},{"kind","USER"}};   // the sound playing now is this preset
        res.set_content(json{{"ok",ok},{"presets",presets}}.dump(),"application/json");
    });

    svr.Post("/api/synth/presets/load", [this](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(dataMutex);
        auto body = json::parse(req.body, nullptr, false);
        std::string name = body.value("name", "");
        json presets = loadPresetsFile(synthPresetsPath);
        for (const auto& p : presets) {
            if (p.value("name", "") == name) {
                const json& pData = p.contains("params") ? p["params"] : p;
                restoreModulePatch(1,pData);
                selectedSoundRefs["synth"]=nullptr;
                selectedSoundRefs["synthPreset"]=json{{"name",name},{"kind","USER"}};
                paramRevCounter.fetch_add(1);
                res.set_content(json({
                    {"ok", true},
                    {"preset", p},
                    {"params", serializeParams(engine.getCurrentParams())}
                }).dump(), "application/json");
                return;
            }
        }
        res.set_content("{\"ok\":false,\"error\":\"Preset no encontrado\"}", "application/json");
    });

    svr.Post("/api/synth/presets/delete", [this](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(dataMutex);
        auto body = json::parse(req.body, nullptr, false);
        std::string name = body.value("name", "");
        json presets = loadPresetsFile(synthPresetsPath);
        presets.erase(std::remove_if(presets.begin(), presets.end(),
            [&](const json& p) { return p.value("name", "") == name; }), presets.end());
        savePresetsFile(synthPresetsPath, presets);
        if(presetRefName(selectedSoundRefs,"synthPreset")==name)selectedSoundRefs["synthPreset"]=nullptr;
        res.set_content(json({{"ok", true}, {"presets", presets}}).dump(), "application/json");
    });

    svr.Post("/api/synth/presets/favorite",[this](const httplib::Request& req,httplib::Response& res){
        const auto b=json::parse(req.body,nullptr,false);
        if(!b.is_object()){res.status=400;res.set_content(R"({"ok":false})","application/json");return;}
        std::lock_guard<std::mutex> lock(dataMutex);
        auto presets=loadPresetsFile(synthPresetsPath);bool found=false;
        for(auto& item:presets)if(item.value("name",std::string{})==b.value("name",std::string{})){
            item["favorite"]=b.value("favorite",true);found=true;break;
        }
        if(!found){res.status=404;res.set_content(R"({"ok":false})","application/json");return;}
        const bool ok=saveJsonAtomic(synthPresetsPath,presets);if(!ok)res.status=500;
        res.set_content(json{{"ok",ok},{"presets",presets}}.dump(),"application/json");
    });

    // v38 INIT PATCH: the whole synth back to a clean starting point. The four layers are
    // reset completely (oscillator, filter, envelopes, LFO, SEQ, inserts, EQ); macros,
    // matrix, mappings, bus FX and the FX rack go too. Layer A stays on (a plain saw) so
    // the patch sounds at once; B-D are clean and off. Nothing is saved until GUARDAR.
    svr.Post("/api/synth/init", [this](const httplib::Request&, httplib::Response& res) {
        {
            std::lock_guard<std::mutex> lock(dataMutex);
            const json init = {{"layers", json::array({json{{"enabled", true}}, json::object(), json::object(), json::object()})}};
            if (!restoreModulePatch(1, init)) {
                res.status = 500;
                res.set_content(R"json({"ok":false,"error":"No se pudo inicializar el patch"})json", "application/json");
                return;
            }
            engine.applyParamById("synthEnabled", 1.f, false);
            selectedSoundRefs["synth"] = nullptr;
            selectedSoundRefs["synthPreset"] = json{{"name", "INIT PATCH"}, {"kind", "INIT"}};
            moduleDirty[1].store(true);
            paramRevCounter.fetch_add(1);
        }
        res.set_content(R"json({"ok":true})json", "application/json");
    });

    svr.Get("/api/synth/wavetables",[this](const httplib::Request&, httplib::Response& res) {
        res.set_content(wavetableListJson().dump(), "application/json");
    });

    // v39: what the WAVETABLE oscillator plays, for the OSC screen (2D / 3D / ESPECTRO): the
    // cycle at a position 0..1 with the spectral morph and the phase distortion applied as
    // the engine does (full band, no unison), its first 64 harmonics and, with stack=K, K
    // cycles across the table for the 3D view. Without the v39 arguments it is the raw table.
    // GET /api/synth/wavetables/preview?index=N&position=0.5[&spec=T&specAmt=A&dist=T&distAmt=A&distPhase=P&stack=K]
    svr.Get("/api/synth/wavetables/preview", [this](const httplib::Request& req, httplib::Response& res) {
        const auto tables=engine.getWavetableSnapshot();
        auto num=[&](const char* k,float d){return req.has_param(k)?float(std::atof(req.get_param_value(k).c_str())):d;};
        const int index=int(num("index",0.f));
        if(!tables||tables->empty()||index<0||index>=int(tables->size())){res.status=404;res.set_content(R"({"ok":false})","application/json");return;}
        const auto& bank=*tables;
        const auto& wt=bank[size_t(index)];
        const auto& nx=bank[size_t((index+1)%int(bank.size()))];
        const float position=std::clamp(num("position",0.f),0.f,1.f);
        const int spec=std::clamp(int(num("spec",0.f)),0,SYNTH_WT_SPECTRAL_COUNT-1);
        const float specAmt=std::clamp(num("specAmt",.5f),0.f,1.f);
        const int dist=std::clamp(int(num("dist",0.f)),0,SYNTH_WT_DISTORT_COUNT-1);
        const float distP=wtspec::distortParam(dist,std::clamp(num("distAmt",.5f),0.f,1.f));
        const float origin=std::clamp(num("distPhase",0.f),0.f,1.f);
        const int stack=std::clamp(int(num("stack",0.f)),0,32);
        const int frames=1+int(wt.extraFrames.size());
        constexpr int N=SYNTH_WAVETABLE_SIZE;
        struct Scratch { wtspec::Spectrum blend; wtspec::Work work; std::array<float,N+1> cycle{}; };
        auto s=std::make_unique<Scratch>();
        auto frame=[&](int k)->const float*{return k==0?wt.data.data():wt.extraFrames[size_t(k-1)].data();};
        // The cycle at pos: frames crossfaded (a single-frame table blends towards the next
        // table, like the engine), then the spectral morph.
        auto build=[&](float pos){
            if(spec>0&&wt.spectra&&!wt.spectra->empty()){
                const auto& fr=*wt.spectra;
                const wtspec::Spectrum* a=&fr[0]; const wtspec::Spectrum* b=nullptr; float w=0.f;
                if(fr.size()>1){
                    const float f=pos*float(fr.size()-1);
                    const int fa=std::min(int(f),int(fr.size())-1),fb=std::min(fa+1,int(fr.size())-1);
                    a=&fr[size_t(fa)];b=&fr[size_t(fb)];w=f-float(fa);
                }else if(nx.spectra&&!nx.spectra->empty()){b=&(*nx.spectra)[0];w=pos;}
                wtspec::blend(*a,b,w,s->blend);
                wtspec::build(spec,specAmt,s->blend,fr.size()>1?&fr:nullptr,pos,wtspec::H-1,s->work,s->cycle.data());
                return;
            }
            const float* A=frame(0); const float* B=nx.data.data(); float w=pos;
            if(frames>1){
                const float f=pos*float(frames-1);
                const int fa=std::min(int(f),frames-1),fb=std::min(fa+1,frames-1);
                A=frame(fa);B=frame(fb);w=f-float(fa);
            }
            for(int n=0;n<N;++n)s->cycle[size_t(n)]=A[n]+(B[n]-A[n])*w;
            s->cycle[N]=s->cycle[0];
        };
        // Read at phase q (0..1) through the phase distortion, like the oscillator.
        auto read=[&](float q){
            float win=1.f;
            const float p=dist>0?wtspec::distortPhase(dist,distP,origin,q,win):q;
            const float x=p*float(N);
            const int i0=std::min(int(x),N-1);
            const float fr=x-float(i0);
            return (s->cycle[size_t(i0)]+(s->cycle[size_t(i0+1)]-s->cycle[size_t(i0)])*fr)*win;
        };
        auto r3=[](float v){return std::round(double(v)*1000.0)/1000.0;};   // double: short JSON
        build(position);
        json pts=json::array();
        for(int i=0;i<256;++i)pts.push_back(r3(read(float(i)/256.f)));
        // Harmonics 1..64 of the distorted cycle (plain DFT of 1024 reads; ~65k MACs).
        std::vector<float> x(static_cast<size_t>(N));
        for(int n=0;n<N;++n)x[size_t(n)]=read(float(n)/float(N));
        json harm=json::array();
        for(int k=1;k<=64;++k){
            double re=0.0,im=0.0;
            const double dw=2.0*3.14159265358979323846*double(k)/double(N);
            for(int n=0;n<N;++n){re+=x[size_t(n)]*std::cos(dw*n);im-=x[size_t(n)]*std::sin(dw*n);}
            harm.push_back(std::round(2.0*std::sqrt(re*re+im*im)/N*10000.0)/10000.0);
        }
        json out={{"ok",true},{"name",wt.name},{"frames",frames},{"points",pts},{"harmonics",harm}};
        if(stack>0){
            json st=json::array();
            for(int j=0;j<stack;++j){
                build(stack==1?0.f:float(j)/float(stack-1));
                json c=json::array();
                for(int i=0;i<64;++i)c.push_back(r3(read(float(i)/64.f)));
                st.push_back(std::move(c));
            }
            out["stack"]=std::move(st);
        }
        res.set_content(out.dump(),"application/json");
    });

    // v37: import a Vital wavetable. Body: { "name": "file name", "content": "<.vitaltable JSON>" }.
    // The file is kept in the user data folder and loaded again, in the same order, at start.
    svr.Post("/api/synth/wavetables/import", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        // v38: a Surge table (.wt, binary) comes as "hex" instead of "content".
        const bool wtFile=body.is_object() && body.contains("hex") && body["hex"].is_string();
        if (!body.is_object() || (!wtFile && (!body.contains("content") || !body["content"].is_string()))) {
            res.status=400; res.set_content(R"({"ok":false,"error":"Falta el contenido del archivo .vitaltable o .wt"})","application/json"); return;
        }
        const auto current=engine.getWavetableSnapshot();
        if (current && current->size()>=size_t(SYNTH_WT_MAX_TABLES)) {
            res.status=409; res.set_content(json{{"ok",false},{"error","Banco wavetable lleno ("+std::to_string(SYNTH_WT_MAX_TABLES)+" tablas)"}}.dump(),"application/json"); return;
        }
        std::string file=body.value("name",std::string(wtFile?"Surge":"Vital"));
        file=fs::path(file).filename().string();
        const std::string ext=wtFile?".wt":".vitaltable";
        if(fs::path(file).extension()!=ext)file+=ext;
        std::string content;
        if(wtFile){
            const std::string& hex=body["hex"].get<std::string>();
            content.reserve(hex.size()/2);
            auto nib=[](char c)->int{return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;};
            for(size_t i=0;i+1<hex.size();i+=2){const int a=nib(hex[i]),b=nib(hex[i+1]);if(a<0||b<0)break;content.push_back(char(a*16+b));}
        }else content=body["content"].get<std::string>();
        auto imported=wtFile?importSurgeWavetable(content,fs::path(file).stem().string()):importVitalTable(content,fs::path(file).stem().string());
        if(imported.ok && wtFile)imported.table.source="wt";
        if(!imported.ok){res.status=400;res.set_content(json{{"ok",false},{"error",imported.error}}.dump(),"application/json");return;}
        // Persist: a unique file name, appended to the manifest (indices of earlier tables never move).
        const fs::path dir=stageUserDataDir()/"wavetables";
        std::error_code ec; fs::create_directories(dir,ec);
        fs::path target=dir/file;
        for(int n=2;fs::exists(target);++n)target=dir/(fs::path(file).stem().string()+" ("+std::to_string(n)+")"+ext);
        { std::ofstream out(target,std::ios::binary); out<<content; }
        json manifest=json::array();
        { std::ifstream in(dir/"index.json"); if(in){ manifest=json::parse(in,nullptr,false); if(!manifest.is_array())manifest=json::array(); } }
        manifest.push_back(target.filename().string());
        saveJsonAtomic(dir/"index.json",manifest);
        engine.addWavetable(imported.table);
        const auto updated=engine.getWavetableSnapshot();
        res.set_content(json{{"ok",true},{"index",updated?int(updated->size())-1:0},{"name",imported.table.name},
            {"frames",1+imported.table.extraFrames.size()},{"warnings",imported.warnings},{"tables",wavetableListJson()}}.dump(),"application/json");
    });

    svr.Post("/api/synth/wavetables/create", [this](const httplib::Request& req, httplib::Response& res) {
        const auto body = json::parse(req.body, nullptr, false);
        if (!body.is_object() || !body.contains("data") || !body["data"].is_array()
            || body["data"].size()<2 || body["data"].size()>SYNTH_WAVETABLE_SIZE) {
            res.status=400;
            res.set_content(R"json({"ok":false,"error":"Se requiere data con 2-1024 muestras (un ciclo)"})json","application/json");
            return;
        }
        const auto current=engine.getWavetableSnapshot();
        if (current && current->size()>=size_t(SYNTH_WT_MAX_TABLES)) {
            res.status=409;
            res.set_content(R"raw({"ok":false,"error":"Banco wavetable lleno"})raw", "application/json");
            return;
        }
        Wavetable wt;
        wt.name=(body.contains("name") && body["name"].is_string())
                    ?body["name"].get<std::string>().substr(0,64):"Custom";
        if(wt.name.empty())wt.name="Custom";
        wt.custom=true;
        for(size_t i=0;i<body["data"].size();++i){
            if(!body["data"][i].is_number()){
                res.status=400;
                res.set_content(R"({"ok":false,"error":"Las muestras deben ser numericas"})","application/json");
                return;
            }
            const double v=body["data"][i].get<double>();
            if(!std::isfinite(v)){
                res.status=400;
                res.set_content(R"({"ok":false,"error":"La tabla contiene valores no finitos"})","application/json");
                return;
            }
        }
        // v37: one cycle of any length (2..1024 samples) resampled to the table size.
        const size_t count=body["data"].size();
        for(size_t i=0;i<size_t(SYNTH_WAVETABLE_SIZE);++i){
            const double pos=double(i)*double(count)/SYNTH_WAVETABLE_SIZE;
            const size_t i0=size_t(pos)%count,i1=(i0+1)%count; const double fr=pos-std::floor(pos);
            const double a=body["data"][i0].get<double>(),b=body["data"][i1].get<double>();
            wt.data[i]=std::clamp(static_cast<float>(a+(b-a)*fr),-1.f,1.f);
        }
        engine.addWavetable(wt);
        const auto updated=engine.getWavetableSnapshot();
        res.set_content(json{{"ok",true},{"index",updated ? updated->size()-1 : 0},
                             {"count",updated ? updated->size() : 0}}.dump(), "application/json");
    });
}

// v37 ----------------------------------------------------------- imported wavetables
json StageApp::wavetableListJson(){
    json arr=json::array();
    const auto tables=engine.getWavetableSnapshot();
    if(tables)for(const auto& wt:*tables)
        arr.push_back({{"name",wt.name},{"custom",wt.custom},{"source",wt.source},{"frames",wt.frameCount()},{"size",SYNTH_WAVETABLE_SIZE}});
    return arr;
}

void StageApp::loadUserWavetables(){
    // v38: the Surge selection shipped with the app (presets/synth/wavetables/surge, GPL-3,
    // see CREDITS.txt) goes right after the 48 factory tables, before the user's imports.
    {
        const fs::path surgeDir=fs::path(findUiDir()).parent_path()/"presets"/"synth"/"wavetables"/"surge";
        std::ifstream idx(surgeDir/"index.json");
        const json list=idx?json::parse(idx,nullptr,false):json();
        if(list.is_array())for(const auto& e:list){
            if(!e.is_object()||!e.contains("file"))continue;
            std::ifstream file(surgeDir/e["file"].get<std::string>(),std::ios::binary);
            if(!file)continue;
            const std::string bytes((std::istreambuf_iterator<char>(file)),{});
            auto imported=importSurgeWavetable(bytes,e.value("name",fs::path(e["file"].get<std::string>()).stem().string()),24);
            if(imported.ok)engine.addWavetable(imported.table);
            else std::cerr<<"[WT] Surge "<<e["file"].get<std::string>()<<": "<<imported.error<<"\n";
        }
    }
    const fs::path dir=stageUserDataDir()/"wavetables";
    std::ifstream in(dir/"index.json");
    if(!in)return;
    const json manifest=json::parse(in,nullptr,false);
    if(!manifest.is_array())return;
    for(const auto& entry:manifest){
        if(!entry.is_string())continue;
        std::ifstream file(dir/entry.get<std::string>(),std::ios::binary);
        if(!file){ std::cerr<<"[WT] Falta la tabla importada "<<entry.get<std::string>()<<"\n"; continue; }
        const std::string text((std::istreambuf_iterator<char>(file)),{});
        const std::string stem=fs::path(entry.get<std::string>()).stem().string();
        auto imported=fs::path(entry.get<std::string>()).extension()==".wt"?importSurgeWavetable(text,stem):importVitalTable(text,stem);
        if(imported.ok && imported.table.source=="surge")imported.table.source="wt";
        if(imported.ok)engine.addWavetable(imported.table);
        else std::cerr<<"[WT] "<<entry.get<std::string>()<<": "<<imported.error<<"\n";
    }
}
