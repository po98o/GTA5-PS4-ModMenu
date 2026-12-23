#pragma once

#include <cstdint>

namespace Config {

constexpr const char* kPluginName    = "GTAV_GoldHEN_Menu";
constexpr const char* kPluginAuthor  = "CustomPRX";
constexpr const char* kPluginVersion = "1.0.0";
constexpr uint32_t    kPluginVerHex  = 0x01000000;

constexpr const char* kTargetTitleEu = "CUSA00411";
constexpr const char* kTargetTitleUs = "CUSA00419";

constexpr uint32_t kInitDelayMs = 8000;

struct PatchProfile {
    const char* label;
    const char* native_table_pattern;
    int32_t     native_table_rip_offset;
    int32_t     native_table_insn_len;
    uint64_t    native_table_rel_offset;
    uint64_t    tick_hook_native_hash;
};

#if defined(GTAV_PATCH_155)
inline constexpr PatchProfile kActiveProfile{
    "1.55",
    "55 48 89 E5 41 56 53 4C 8D 35 ? ? ? ? 49 8B 9E 30 05 00 00",
    10,
    14,
    0x00000000, // 1.55 offset disabled for 1.56 test
    0xF25D331DC2627BBCULL
};
#elif defined(GTAV_PATCH_146)
inline constexpr PatchProfile kActiveProfile{
    "1.46",
    nullptr,
    3,
    7,
    0x00000000,
    0xF25D331DC2627BBCULL
};
#elif defined(GTAV_PATCH_148)
inline constexpr PatchProfile kActiveProfile{
    "1.48",
    nullptr,
    3,
    7,
    0x00000000,
    0xF25D331DC2627BBCULL
};
#else
inline constexpr PatchProfile kActiveProfile{
    "Custom",
    nullptr,
    3,
    7,
    0x00000000,
    0xF25D331DC2627BBCULL
};
#endif

} // namespace Config
