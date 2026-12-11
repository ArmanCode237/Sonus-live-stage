#pragma once
// v37: size + modification time of a file in ONE representation for every build.
//
// The PCM caches (NPCACHE5 .npcache and .nvscache) are shared by the standalone app
// (MinGW / GCC) and the VST3 (MSVC). std::filesystem::file_time_type has a different epoch
// and resolution in each standard library (GCC: ns from 2174, MSVC: 100 ns from 1601), so a
// cache written by one build looked stale to the other: every switch between the app and
// the plug-in decoded the instruments again and rewrote the caches (~20 GB in one session).
// Here the time always is the OS value: Windows FILETIME (100 ns ticks since 1601-01-01);
// on macOS / Linux, stat() converted to the same unit. MSVC-written caches stay valid.
#include <cstdint>
#include <filesystem>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace SonusDSP {
/** Size (bytes) and last write time (100 ns ticks since 1601, UTC) of a regular file. */
inline bool fileStamp(const std::filesystem::path& file, uint64_t& size, int64_t& mtime) {
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExW(file.wstring().c_str(), GetFileExInfoStandard, &d)) return false;
    if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    size = (uint64_t(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    mtime = int64_t((uint64_t(d.ftLastWriteTime.dwHighDateTime) << 32) | d.ftLastWriteTime.dwLowDateTime);
    return true;
#else
    struct stat st{};
    if (::stat(file.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    size = uint64_t(st.st_size);
#if defined(__APPLE__)
    const int64_t sec = st.st_mtimespec.tv_sec, nsec = st.st_mtimespec.tv_nsec;
#else
    const int64_t sec = st.st_mtim.tv_sec, nsec = st.st_mtim.tv_nsec;
#endif
    mtime = (sec + 11644473600LL) * 10000000LL + nsec / 100;   // Unix → FILETIME ticks
    return true;
#endif
}
}
