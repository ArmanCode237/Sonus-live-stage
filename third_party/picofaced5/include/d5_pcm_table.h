// Generated from tools/d5_extract/d5_sample_table.json (PicoFaceD5, GPL-3.0-or-later) -- do not edit.
//
// The D-50's sample table is not in any ROM: the MB87136 resolves PCM numbers to addresses in its own
// mask ROM. PicoFaceD5 reconstructed it from the decoded audio; these are offsets into the user's own
// decoded PCM space (262144 words), not Roland data.
#pragma once

#include <cstdint>

namespace d5 {

struct PcmSample {
    uint32_t start;      // in samples, into the decoded PCM space
    uint32_t length;     // 48..76: exactly one cycle, so the loop is the entry
    bool     looped;     // 48..76 are the sustained loops
    float    root_hz;    // natural pitch of the material, informational only
    char     name[7];
};

inline constexpr uint32_t kPcmSampleRate = 32000;
inline constexpr uint32_t kPcmWords      = 262144;
inline constexpr int      kPcmCount      = 100;

inline constexpr PcmSample kPcmSamples[kPcmCount] = {
    {      0,   4096, false,    31.25f, "Marmba" },  //   1
    {   4096,   4096, false,   500.00f, "Vibes" },  //   2
    {   8192,   4096, false,   500.00f, "Xylo1" },  //   3
    {  12288,   4096, false,   250.00f, "Xylo2" },  //   4
    {  16384,   8192, false,    62.50f, "Log_Bs" },  //   5
    {  24576,   2048, false,    62.50f, "Hammer" },  //   6
    {  26624,   2048, false,   500.00f, "JpnDrm" },  //   7
    {  28672,   2048, false,   125.00f, "Kalmba" },  //   8
    {  30720,   2048, false,   250.00f, "Pluck" },  //   9
    {  32768,   2048, false,    62.50f, "Chink" },  //  10
    {  34816,   2048, false,   125.00f, "Agogo" },  //  11
    {  36864,   4096, false,   125.00f, "3angle" },  //  12
    {  40960,   4096, false,  1000.00f, "Bells" },  //  13
    {  45056,   2048, false,    31.25f, "Nails" },  //  14
    {  47104,   2048, false,   250.00f, "Pick" },  //  15
    {  49152,   8192, false,    62.50f, "Lpiano" },  //  16
    {  57344,   8192, false,   250.00f, "Mpiano" },  //  17
    {  65536,   8192, false,   500.00f, "Hpiano" },  //  18
    {  73728,   8192, false,   125.00f, "Harpsi" },  //  19
    {  81920,   4096, false,  1000.00f, "Harp" },  //  20
    {  86016,   4096, false,   250.00f, "OrgPrc" },  //  21
    {  90112,   4096, false,   125.00f, "Steel" },  //  22
    {  94208,   4096, false,   250.00f, "Nylon" },  //  23
    {  98304,   4096, false,   125.00f, "Eguit1" },  //  24
    { 102400,   4096, false,   250.00f, "Eguit2" },  //  25
    { 106496,   4096, false,   250.00f, "Dirt" },  //  26
    { 110592,   4096, false,    62.50f, "P_Bass" },  //  27
    { 114688,   4096, false,    62.50f, "Pop" },  //  28
    { 118784,   4096, false,   125.00f, "Thump" },  //  29
    { 122880,   4096, false,   125.00f, "Uprite" },  //  30
    { 126976,   4096, false,   500.00f, "Clarnt" },  //  31
    { 131072,   4096, false,  1000.00f, "Breath" },  //  32
    { 135168,   4096, false,   500.00f, "Steam" },  //  33
    { 139264,   4096, false,  1000.00f, "FluteH" },  //  34
    { 143360,   4096, false,   500.00f, "FluteL" },  //  35
    { 147456,   2048, false,    31.25f, "Guiro" },  //  36
    { 149504,   2048, false,  1000.00f, "IndFlt" },  //  37
    { 151552,   4096, false,   500.00f, "Harmo" },  //  38
    { 155648,   2048, false,   125.00f, "Lips1" },  //  39
    { 157696,   2048, false,   250.00f, "Lips2" },  //  40
    { 159744,   4096, false,  1000.00f, "Trumpt" },  //  41
    { 163840,   4096, false,  1000.00f, "Bones" },  //  42
    { 167936,   4096, false,    31.25f, "Contra" },  //  43
    { 172032,   4096, false,   125.00f, "Cello" },  //  44
    { 176128,   4096, false,   500.00f, "VioBow" },  //  45
    { 180224,   4096, false,  1000.00f, "Violns" },  //  46
    { 184320,   4096, false,    62.50f, "Pizz" },  //  47
    { 188416,    512, true ,    62.50f, "Drawbr" },  //  48
    { 190464,    128, true ,   250.00f, "Horgan" },  //  49
    { 192512,    256, true ,   125.00f, "Lorgan" },  //  50
    { 194560,    256, true ,   125.00f, "EP_lp1" },  //  51
    { 196608,    256, true ,   125.00f, "EP_lp2" },  //  52
    { 198656,    512, true ,    62.50f, "CLAVlp" },  //  53
    { 200704,    512, true ,    62.50f, "HC_lp" },  //  54
    { 202752,    512, true ,    62.50f, "EB_lp1" },  //  55
    { 204800,    256, true ,   125.00f, "AB_lp" },  //  56
    { 206848,    512, true ,    62.50f, "EB_lp2" },  //  57
    { 208896,    512, true ,    62.50f, "EB_lp3" },  //  58
    { 210944,    256, true ,   125.00f, "EG_lp" },  //  59
    { 212992,    512, true ,    62.50f, "CELLlp" },  //  60
    { 215040,    128, true ,   250.00f, "VIOLlp" },  //  61
    { 217088,    512, true ,    62.50f, "Reedlp" },  //  62
    { 219136,    256, true ,   125.00f, "SAXlp1" },  //  63
    { 221184,    256, true ,   125.00f, "SAXlp2" },  //  64
    { 223232,    128, true ,   250.00f, "Aah_lp" },  //  65
    { 225280,   1024, true ,    31.25f, "Ooh_lp" },  //  66
    { 227328,    256, true ,   125.00f, "Manlp1" },  //  67
    { 229376,   2048, true ,    15.62f, "Spect1" },  //  68
    { 231424,   2048, true ,    15.62f, "Spect2" },  //  69
    { 233472,   2048, true ,    15.62f, "Spect3" },  //  70
    { 235520,   2048, true ,    15.62f, "Spect4" },  //  71
    { 237568,   2048, true ,    15.62f, "Spect5" },  //  72
    { 239616,   2048, true ,    15.62f, "Spect6" },  //  73
    { 241664,   2048, true ,    15.62f, "Spect7" },  //  74
    { 243712,    256, true ,   125.00f, "Manlp2" },  //  75
    { 245760,  16384, true ,     0.00f, "Noise" },  //  76
    { 200704,   4096, true ,    62.50f, "Loop01" },  //  77
    { 208896,   4096, true ,    62.50f, "Loop02" },  //  78
    { 212992,   4096, true ,    62.50f, "Loop03" },  //  79
    { 217088,   4096, true ,    62.50f, "Loop04" },  //  80
    { 225280,   4096, true ,    31.25f, "Loop05" },  //  81
    { 241664,   4096, true ,    15.62f, "Loop06" },  //  82
    { 212992,  16384, true ,    62.50f, "Loop07" },  //  83
    { 229376,  16384, true ,    15.62f, "Loop08" },  //  84
    {  49152,  16384, true ,    62.50f, "Loop09" },  //  85
    {  32768,  16384, true ,    62.50f, "Loop10" },  //  86
    { 131072,   8192, true ,  1000.00f, "Loop11" },  //  87
    { 139264,   8192, true ,  1000.00f, "Loop12" },  //  88
    { 147456,   4096, true ,    31.25f, "Loop13" },  //  89
    { 131072,  16384, true ,  1000.00f, "Loop14" },  //  90
    { 155648,   8192, true ,   125.00f, "Loop15" },  //  91
    { 180224,  16384, true ,  1000.00f, "Loop16" },  //  92
    { 188416,   8192, true ,    62.50f, "Loop17" },  //  93
    { 114688,   8192, true ,    62.50f, "Loop18" },  //  94
    {   4096,  32768, true ,   500.00f, "Loop19" },  //  95
    { 163840,  32768, true ,  1000.00f, "Loop20" },  //  96
    { 196608,  32768, true ,   125.00f, "Loop21" },  //  97
    {  65536,  65536, true ,   500.00f, "Loop22" },  //  98
    { 131072,  65536, true ,  1000.00f, "Loop23" },  //  99
    { 196608,  65536, true ,   125.00f, "Loop24" },  // 100
};

}  // namespace d5
