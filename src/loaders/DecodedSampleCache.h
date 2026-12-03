#pragma once
#include "../core/StageTypes.h"
#include <filesystem>
#include <set>
#include <string>

namespace SonusDSP {
// Versioned, non-destructive PCM16 cache for NW1, SFZ/WAV and SF2 programs.
// NPNo retains its verified NPCACHE5 reader/writer. All methods are control-thread only.
class DecodedSampleCache {
public:
    static void setDirectory(const std::filesystem::path& directory);
    static std::filesystem::path directory();
    static bool supports(const std::string& path);
    static std::filesystem::path cachePath(const std::string& source, int sf2Preset=-1);
    static bool containsFresh(const std::string& source, int sf2Preset=-1);
    static bool load(const std::string& source, int sf2Preset, PianoInstrument& out);
    static bool store(const std::string& source, int sf2Preset, const PianoInstrument& bank);
    // Explicit library relocation only. Rebinds validated cache metadata when
    // original size and mtime are unchanged. SFZ dependencies require rebuild.
    static bool rebindRelocated(const std::string& oldSource,const std::string& newSource,int sf2Preset=-1);

    // v36 storage management of the cache folder (.nvscache and NPCACHE5 .npcache).
    // `keep` holds the file names (not paths) of the caches whose source is still in use.
    // Only this app's own cache files are ever touched: other files in the folder, and
    // temporary files younger than 15 minutes (a writer may still be busy), are left alone.
    // A cache in use by a running load (locked on Windows) is skipped and counted as busy.
    struct Usage {
        uint64_t files=0, bytes=0;               // cache files found (before removal)
        uint64_t usedFiles=0, usedBytes=0;       // belong to a source in use
        uint64_t unusedFiles=0, unusedBytes=0;   // orphan, duplicate or obsolete (e.g. SF2 before v35)
        uint64_t tempFiles=0, tempBytes=0;       // abandoned temporary files
        uint64_t removedFiles=0, removedBytes=0, busyFiles=0;
        uint64_t freeBytes=0;                    // free space on the cache drive afterwards
    };
    enum class Clean { None, Unused, All };
    static Usage maintain(const std::set<std::string>& keep, Clean mode);
};
}
