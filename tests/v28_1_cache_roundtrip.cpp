// Assertions carry the checks (some with side effects): keep them in Release builds.
#undef NDEBUG
#include "../src/loaders/DecodedSampleCache.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <chrono>
#include <set>
namespace fs=std::filesystem;
using namespace SonusDSP;
int main(){
    auto tmp=fs::temp_directory_path()/ ("nvs_v281_test_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(tmp/"source");fs::create_directories(tmp/"pcm");
    DecodedSampleCache::setDirectory(tmp/"pcm");
    const auto path=tmp/"source/test.nsmp3";
    {std::ofstream o(path,std::ios::binary);o<<"fake format for roundtrip metadata test";}
    PianoInstrument original;
    original.name="Cache test";original.variant="str";original.formatType="NSMP3";
    original.zoneCount=1;original.memoryMB=0.25;
    original.sampleUnison.available=true;original.sampleUnison.detuneRaw[0]=23;
    original.sampleVibrato.available=true;original.sampleVibrato.raw[4]=44;
    original.repeatAlternateKeys[64][0]=5;original.repeatAlternateCounts[64]=1;
    StrokeSample s;s.index=11;s.sampleRate=35002;s.frames=8192;s.sampleScale=1.f/32768.f;
    s.lokey=2;s.hikey=84;s.lovel=10;s.hivel=95;
    s.flags=1;s.alternateStartFrame=210;
    s.loop={true,false,2000,256,2256};s.decayCoef=1.0f;
    s.pcmL.resize(s.frames);s.pcmR.resize(s.frames);
    for(uint32_t i=0;i<s.frames;++i){s.pcmL[i]=int16_t((i*7)%32767);s.pcmR[i]=int16_t(1234-(i*5)%2345);}
    s.readyFrames->store(s.frames);
    original.strokes.push_back(std::move(s));
    assert(DecodedSampleCache::store(path.string(),-1,original));
    assert(DecodedSampleCache::containsFresh(path.string()));
    PianoInstrument restored;
    assert(DecodedSampleCache::load(path.string(),-1,restored));
    assert(restored.name==original.name && restored.zoneCount==1 && restored.strokes.size()==1);
    assert(restored.sampleUnison.detuneRaw[0]==23 && restored.sampleVibrato.raw[4]==44);
    assert(restored.repeatAlternateCounts[64]==1 && restored.repeatAlternateKeys[64][0]==5);
    const auto& a=restored.strokes[0];const auto& b=original.strokes[0];
    assert(a.loop.start==2000&&a.loop.end==2256&&a.decayCoef==1.0f);
    assert(a.pcmL==b.pcmL&&a.pcmR==b.pcmR&&a.sampleScale==b.sampleScale);
    assert(a.readyFrames->load()==a.frames&&a.alternateStartFrame==210);
    assert(!DecodedSampleCache::containsFresh(path.string(),5));
    assert(!DecodedSampleCache::load(path.string(),5,restored));
    // A corrupted but date-matching file must not publish any PCM.
    const auto cached=DecodedSampleCache::cachePath(path.string());
    {std::fstream f(cached,std::ios::binary|std::ios::in|std::ios::out);assert(f);
      f.seekg(-1,std::ios::end);char bad=0;f.read(&bad,1);
      bad^=0x7f;f.seekp(-1,std::ios::end);f.write(&bad,1);}
    PianoInstrument corrupted;
    assert(!DecodedSampleCache::load(path.string(),-1,corrupted));
    assert(corrupted.strokes.empty());
    assert(DecodedSampleCache::store(path.string(),-1,original));
    {std::ofstream f(path,std::ios::app);f<<"changed";}
    assert(!DecodedSampleCache::containsFresh(path.string()));
    assert(!DecodedSampleCache::load(path.string(),-1,corrupted));
    // Dependencies: changing a WAV in the SFZ folder invalidates its PCM cache.
    auto sfz=tmp/"source/test.sfz";auto wav=tmp/"source/a.wav";
    {std::ofstream f(sfz);f<<"<region> sample=a.wav key=60";}
    {std::ofstream f(wav);f<<"placeholder WAV bytes";}
    assert(DecodedSampleCache::store(sfz.string(),-1,original));
    assert(DecodedSampleCache::containsFresh(sfz.string()));
    {std::ofstream f(wav,std::ios::app);f<<"extra sample";}
    assert(!DecodedSampleCache::containsFresh(sfz.string()));
    // v36: checksums are verified in parallel. A flipped byte in the PCM of any one of
    // many strokes still rejects the whole cache.
    {
        auto multi=tmp/"source/multi.sfz";
        {std::ofstream f(multi);f<<"<region> sample=a.wav key=60";}
        PianoInstrument many=original;many.strokes.clear();
        for(int k=0;k<24;++k){
            StrokeSample s=original.strokes[0];
            s.readyFrames=std::make_shared<std::atomic<uint32_t>>(s.frames);
            s.publishedAutoLoop=std::make_shared<std::atomic<uint64_t>>(0);
            for(auto& v:s.pcmL)v=int16_t(v+k);
            many.strokes.push_back(std::move(s));
        }
        assert(DecodedSampleCache::store(multi.string(),-1,many));
        PianoInstrument back;
        assert(DecodedSampleCache::load(multi.string(),-1,back)&&back.strokes.size()==24);
        for(int k=0;k<24;++k)assert(back.strokes[k].pcmL==many.strokes[k].pcmL);
        const auto file=DecodedSampleCache::cachePath(multi.string());
        {std::fstream f(file,std::ios::binary|std::ios::in|std::ios::out);assert(f);
          f.seekg(0,std::ios::end);const auto mid=std::streamoff(f.tellg())*2/3;
          f.seekg(mid);char bad=0;f.read(&bad,1);bad^=0x55;f.seekp(mid);f.write(&bad,1);}
        PianoInstrument rejected;
        assert(!DecodedSampleCache::load(multi.string(),-1,rejected)&&rejected.strokes.empty());
    }
    // v36 storage management: only this app's cache files are counted or removed; the
    // caches named in `keep` survive "unused"; young temporary files are never touched.
    {
        const auto dir=DecodedSampleCache::directory();
        for(const auto& e:fs::directory_iterator(dir))fs::remove(e.path());
        auto put=[&](const std::string& name,size_t bytes){std::ofstream f(dir/name,std::ios::binary);f<<std::string(bytes,'x');};
        put("00000000000000aa.nvscache",100);   // in use
        put("00000000000000bb.npcache",200);    // in use (NPCACHE5)
        put("00000000000000cc.nvscache",300);   // orphan
        put("00000000000000dd.npcache",400);    // orphan
        put("00000000000000ee.npcache.tmp.1.2",50);                                     // abandoned
        fs::last_write_time(dir/"00000000000000ee.npcache.tmp.1.2",fs::file_time_type::clock::now()-std::chrono::hours(2));
        put("00000000000000ff.nvscache.tmp.3.4",60);                                    // being written
        put("notes.txt",7);put("photo.nvscache.bak",8);put("xyz.nvscache",9);           // not ours
        const std::set<std::string> keep={"00000000000000aa.nvscache","00000000000000BB.npcache"};
        auto u=DecodedSampleCache::maintain(keep,DecodedSampleCache::Clean::None);
        assert(u.files==4&&u.bytes==1000&&u.usedFiles==2&&u.usedBytes==300);
        assert(u.unusedFiles==2&&u.unusedBytes==700&&u.tempFiles==1&&u.tempBytes==50&&u.removedFiles==0);
        u=DecodedSampleCache::maintain(keep,DecodedSampleCache::Clean::Unused);
        assert(u.removedFiles==3&&u.removedBytes==750);
        assert(fs::exists(dir/"00000000000000aa.nvscache")&&fs::exists(dir/"00000000000000bb.npcache"));
        assert(!fs::exists(dir/"00000000000000cc.nvscache")&&!fs::exists(dir/"00000000000000ee.npcache.tmp.1.2"));
        u=DecodedSampleCache::maintain(keep,DecodedSampleCache::Clean::All);
        assert(u.removedFiles==2&&!fs::exists(dir/"00000000000000aa.nvscache"));
        for(const char* other:{"00000000000000ff.nvscache.tmp.3.4","notes.txt","photo.nvscache.bak","xyz.nvscache"})
            assert(fs::exists(dir/other));
    }
    fs::remove_all(tmp);
    std::cout<<"v28.1 cache metadata/PCM integrity, corruption, SF2 identity and SFZ dependencies OK\n";
    std::cout<<"v36 parallel checksum verification and cache storage management OK\n";
}
