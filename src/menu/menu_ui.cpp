#include "natives/invoker.hpp"
#include "menu/menu_ui.hpp"

#include <cstdio>
#include <cstring>

#include "menu/features.hpp"
#include "natives/natives.hpp"

namespace MenuUI {

namespace {

// GTA V Pad Control IDs (PS4 DualShock 4)
constexpr int kCtrlFrontendDown   = 187;
constexpr int kCtrlFrontendUp     = 188;
constexpr int kCtrlFrontendLeft   = 189;
constexpr int kCtrlFrontendRight  = 190;
constexpr int kCtrlFrontendAccept = 201; // Cross
constexpr int kCtrlFrontendCancel = 202; // Circle
constexpr int kCtrlFrontendSquare = 203; // Square
constexpr int kCtrlFrontendLB     = 205; // L1
constexpr int kCtrlFrontendRB     = 206; // R1

constexpr float kMenuX      = 0.82f;
constexpr float kMenuWidth  = 0.24f;
constexpr float kHeaderY    = 0.14f;
constexpr float kHeaderH    = 0.075f;
constexpr float kSubBarH    = 0.032f;
constexpr float kRowH       = 0.034f;

constexpr Theme kThemes[] = {
    { "mksr",          {150, 110, 255, 240}, {255, 255, 255, 255}, { 14,  10,  30, 215}, {170, 150, 255, 235}, {240, 238, 255, 255} },
    { "Neon Cyan",     {  0, 195, 235, 235}, { 10,  15,  20, 255}, { 10,  14,  22, 205}, {  0, 195, 235, 210}, {240, 250, 255, 255} },
    { "Crimson Red",   {205,  35,  45, 235}, {255, 255, 255, 255}, { 16,  12,  14, 205}, {205,  35,  45, 215}, {245, 245, 245, 255} },
    { "Emerald Green", { 35, 190, 105, 235}, { 10,  20,  15, 255}, { 12,  18,  14, 205}, { 35, 190, 105, 215}, {245, 255, 245, 255} },
};

State g_state{};
const char* g_current_title    = nullptr;
const char* g_current_subtitle = nullptr;
const char* g_active_desc      = nullptr;

const Theme& ActiveTheme() {
    const int count = static_cast<int>(sizeof(kThemes) / sizeof(kThemes[0]));
    int idx = g_state.theme_index;
    if (idx < 0 || idx >= count) idx = 0;
    return kThemes[idx];
}

void DrawRect(float x, float y, float w, float h, Color c) {
    GRAPHICS::DRAW_RECT(x, y, w, h, c.r, c.g, c.b, c.a);
}

// Purple -> blue blend, drawn as thin vertical strips.
void DrawGradient(float x, float y, float w, float h, int alpha) {
    constexpr int kSteps = 16;
    const float step = w / kSteps;
    const float left = x - (w * 0.5f);
    for (int i = 0; i < kSteps; ++i) {
        const float t = static_cast<float>(i) / (kSteps - 1);
        const Color c{ static_cast<int>(140 - 110 * t), static_cast<int>(40 + 90 * t),
                       static_cast<int>(220 + 35 * t), alpha };
        DrawRect(left + step * (static_cast<float>(i) + 0.5f), y, step, h, c);
    }
}

void PlayUiSound(const char* name) {
    AUDIO::PLAY_SOUND_FRONTEND(-1, name, "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
}

bool CheckToggleComboPressed() {
    if (g_state.keybind_index == 1) {
        return PAD::IS_DISABLED_CONTROL_PRESSED(0, kCtrlFrontendRight) &&
               PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCtrlFrontendSquare);
    }
    if (g_state.keybind_index == 2) {
        return PAD::IS_DISABLED_CONTROL_PRESSED(0, kCtrlFrontendRB) &&
               PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCtrlFrontendSquare);
    }
    return PAD::IS_DISABLED_CONTROL_PRESSED(0, kCtrlFrontendLB) &&
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCtrlFrontendRight);
}

void DisableConflictingControls() {
    const int exclusive[] = {
        kCtrlFrontendDown, kCtrlFrontendUp, kCtrlFrontendLeft, kCtrlFrontendRight,
        kCtrlFrontendAccept, kCtrlFrontendCancel, kCtrlFrontendSquare
    };
    for (int ctrl : exclusive) {
        PAD::DISABLE_CONTROL_ACTION(0, ctrl, true);
        PAD::SET_INPUT_EXCLUSIVE(0, ctrl);
    }

    const int blocked[] = {
        19 /* Character Wheel */, 21 /* Sprint */, 22 /* Jump */, 27 /* Phone */,
        37 /* Weapon Wheel */, 48 /* HUD Special */, 85 /* Radio Wheel */,
        172, 173, 174, 175, 176, 177 /* Cellphone D-Pad/Buttons */
    };
    for (int ctrl : blocked) {
        PAD::DISABLE_CONTROL_ACTION(0, ctrl, true);
    }
}

int g_saved[24] = {};           // cursor position per menu

void HandleNavigationInput() {
    ++g_state.frame_counter;
    g_state.just_pressed_select = false;
    g_state.just_pressed_left   = false;
    g_state.just_pressed_right  = false;

    if (CheckToggleComboPressed()) {
        if (g_state.current_menu == SubmenuId::Closed) {
            g_state.history_depth = 0;
            g_state.option_index  = g_saved[static_cast<int>(SubmenuId::Main)];
            g_state.current_menu  = SubmenuId::Main;
            PlayUiSound("YES");
        } else {
            g_saved[static_cast<int>(g_state.current_menu)] = g_state.option_index;
            g_state.current_menu  = SubmenuId::Closed;
            PlayUiSound("BACK");
        }
        g_state.last_nav_tick = g_state.frame_counter;
        return;
    }

    if (g_state.current_menu == SubmenuId::Closed) return;

    DisableConflictingControls();

    const bool can_repeat = (g_state.frame_counter - g_state.last_nav_tick) > 8;

    auto pressed_or_held = [can_repeat](int ctrl) -> bool {
        if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, ctrl)) return true;
        return can_repeat && PAD::IS_DISABLED_CONTROL_PRESSED(0, ctrl);
    };

    if (pressed_or_held(kCtrlFrontendUp)) {
        if (g_state.option_count > 0) {
            g_state.option_index = (g_state.option_index - 1 + g_state.option_count) % g_state.option_count;
            PlayUiSound("NAV_UP_DOWN");
        }
        g_state.last_nav_tick = g_state.frame_counter;
    } else if (pressed_or_held(kCtrlFrontendDown)) {
        if (g_state.option_count > 0) {
            g_state.option_index = (g_state.option_index + 1) % g_state.option_count;
            PlayUiSound("NAV_UP_DOWN");
        }
        g_state.last_nav_tick = g_state.frame_counter;
    }

    g_state.just_pressed_left   = pressed_or_held(kCtrlFrontendLeft);
    g_state.just_pressed_right  = pressed_or_held(kCtrlFrontendRight);
    g_state.just_pressed_select = PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCtrlFrontendAccept);
    // Short gap between two X presses so one tap never counts twice.
    static int last_select = -100;
    if (g_state.just_pressed_select) {
        if (g_state.frame_counter - last_select < 3) g_state.just_pressed_select = false;
        else last_select = g_state.frame_counter;
    }

    if (g_state.just_pressed_left || g_state.just_pressed_right) {
        g_state.last_nav_tick = g_state.frame_counter;
        PlayUiSound("NAV_UP_DOWN");
    }
    if (g_state.just_pressed_select) {
        PlayUiSound("SELECT");
    }

    if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCtrlFrontendCancel)) {
        PlayUiSound("BACK");
        GoBack();
    }
}

bool IsRowVisible(int row_idx, int& visible_slot_out) {
    const int max_v = g_state.max_visible;
    int start = 0;

    // option_count is still growing while drawing, so scroll by index only.
    if (g_state.option_index >= max_v) {
        start = g_state.option_index - max_v + 1;
    }
    if (row_idx < start || row_idx >= start + max_v) {
        return false;
    }
    visible_slot_out = row_idx - start;
    return true;
}

float RowCenterY(int visible_slot) {
    const float first_row_top = kHeaderY + (kHeaderH * 0.5f) + kSubBarH;
    return first_row_top + (static_cast<float>(visible_slot) + 0.5f) * kRowH;
}

bool DrawBaseRow(const char* label, const char* right_text, Color right_color, const char* desc) {
    const int row_idx = g_state.option_count++;
    const bool selected = (row_idx == g_state.option_index);

    if (selected && desc) {
        g_active_desc = desc;
    }

    int slot = 0;
    if (IsRowVisible(row_idx, slot)) {
        const Theme& t = ActiveTheme();
        const float y = RowCenterY(slot);
        const bool gradient = selected && g_state.theme_index == 0;
        if (gradient) {
            DrawGradient(kMenuX, y, kMenuWidth, kRowH, 235);
        } else {
            DrawRect(kMenuX, y, kMenuWidth, kRowH, selected ? t.highlight : t.background);
        }

        const Color label_col = gradient ? Color{255, 255, 255, 255} : selected ? Color{15, 15, 15, 255} : t.text;
        DrawText(label, kMenuX - (kMenuWidth * 0.47f), y - 0.013f, 0.34f, label_col, 0, false, false);

        if (right_text && *right_text) {
            const Color badge_col = gradient ? Color{255, 255, 255, 255} : selected ? Color{15, 15, 15, 255} : right_color;
            DrawText(right_text, kMenuX + (kMenuWidth * 0.47f), y - 0.013f, 0.33f, badge_col, 0, false, true);
        }
    }

    return selected;
}

} // namespace

State& GetState() { return g_state; }

// Arabic labels, already shaped and reversed because the game draws left to right.
struct Word { const char* en; const char* ar; };
constexpr Word kArabic[] = {
    { "Car Theft", "ﺕﺍﺭﺎﻴﺴﻟﺍ ﺔﻗﺮﺳ" },
    { "MAIN MENU", "ﺔﻴﺴﻴﺋﺮﻟﺍ ﺔﻤﺋﺎﻘﻟﺍ" },
    { "Self / Player", "ﺐﻋﻼﻟﺍ" },
    { "SELF / PLAYER", "ﺐﻋﻼﻟﺍ" },
    { "Weapons", "ﺔﺤﻠﺳﻷﺍ" },
    { "WEAPONS", "ﺔﺤﻠﺳﻷﺍ" },
    { "Vehicles", "ﺕﺍﺭﺎﻴﺴﻟﺍ" },
    { "VEHICLES", "ﺕﺍﺭﺎﻴﺴﻟﺍ" },
    { "Favorite", "ﺔﻠﻀﻔﻤﻟﺍ" },
    { "FAVORITE", "ﺔﻠﻀﻔﻤﻟﺍ" },
    { "Teleport", "ﻝﺎﻘﺘﻧﻻﺍ" },
    { "TELEPORT", "ﻝﺎﻘﺘﻧﻻﺍ" },
    { "World & Time", "ﺖﻗﻮﻟﺍﻭ ﻢﻟﺎﻌﻟﺍ" },
    { "WORLD & TIME", "ﺖﻗﻮﻟﺍﻭ ﻢﻟﺎﻌﻟﺍ" },
    { "Settings", "ﺕﺍﺩﺍﺪﻋﻹﺍ" },
    { "SETTINGS", "ﺕﺍﺩﺍﺪﻋﻹﺍ" },
    { "Scripts", "ﺕﺎﺘﺑﺮﻜﺴﻟﺍ" },
    { "SCRIPTS", "ﺕﺎﺘﺑﺮﻜﺴﻟﺍ" },
    { "God Mode", "ﺩﻮﻠﺨﻟﺍ ﻊﺿﻭ" },
    { "Never Wanted", "ﺔﻴﺑﻮﻠﻄﻣ ﻥﻭﺪﺑ" },
    { "Clear Wanted Level", "ﺔﻴﺑﻮﻠﻄﻤﻟﺍ ﺢﺴﻣ" },
    { "Set 5-Star Wanted", "ﻡﻮﺠﻧ ﺲﻤﺧ" },
    { "Super Jump", "ﺔﻴﻟﺎﻋ ﺓﺰﻔﻗ" },
    { "Fast Run", "ﻊﻳﺮﺳ ﻱﺮﺟ" },
    { "Fast Swim", "ﺔﻌﻳﺮﺳ ﺔﺣﺎﺒﺳ" },
    { "Infinite Stamina", "ﻲﻬﺘﻨﻳ ﻻ ﺲﻔﻧ" },
    { "Explosive Melee", "ﺮﺠﻔﺘﻣ ﺏﺮﺿ" },
    { "Invisibility", "ﺀﺎﻔﺘﺧﺍ" },
    { "Disable Ragdoll", "ﻁﻮﻘﺴﻟﺍ ﻊﻨﻣ" },
    { "Heal & Max Armor", "ﻉﺭﺩﻭ ﺔﺤﺻ" },
    { "Clean Player", "ﺐﻋﻼﻟﺍ ﻒﻴﻈﻨﺗ" },
    { "Characters", "ﺕﺎﻴﺼﺨﺸﻟﺍ" },
    { "CHARACTERS", "ﺕﺎﻴﺼﺨﺸﻟﺍ" },
    { "Walk Style", "ﺔﻴﺸﻤﻟﺍ" },
    { "WALK STYLE", "ﺔﻴﺸﻤﻟﺍ" },
    { "Drone Camera", "ﻥﻭﺭﺪﻟﺍ ﺍﺮﻴﻣﺎﻛ" },
    { "Give All Weapons", "ﺔﺤﻠﺳﻷﺍ ﻞﻛ" },
    { "Infinite Ammo", "ﻲﻬﺘﻨﺗ ﻻ ﺓﺮﻴﺧﺫ" },
    { "No Reload", "ﺔﺌﺒﻌﺗ ﻥﻭﺪﺑ" },
    { "Explosive Ammo", "ﺮﺠﻔﺘﻣ ﺹﺎﺻﺭ" },
    { "Fire Ammo", "ﻱﺭﺎﻧ ﺹﺎﺻﺭ" },
    { "One-Hit Kill", "ﺔﺑﺮﻀﺑ ﻞﺘﻗ" },
    { "Rapid Fire", "ﻊﻳﺮﺳ ﻕﻼﻃﺇ" },
    { "Teleport Gun", "ﻝﺎﻘﺘﻧﻻﺍ ﺡﻼﺳ" },
    { "Delete Gun", "ﻑﺬﺤﻟﺍ ﺡﻼﺳ" },
    { "Vehicle Gun", "ﺕﺍﺭﺎﻴﺴﻟﺍ ﺡﻼﺳ" },
    { "Vehicle Spawner", "ﺕﺍﺭﺎﻴﺴﻟﺍ ﺀﺎﻋﺪﺘﺳﺍ" },
    { "VEHICLE SPAWNER", "ﺕﺍﺭﺎﻴﺴﻟﺍ ﺀﺎﻋﺪﺘﺳﺍ" },
    { "Engine Sound", "ﺔﻨﻴﻜﻤﻟﺍ ﺕﻮﺻ" },
    { "ENGINE SOUND", "ﺔﻨﻴﻜﻤﻟﺍ ﺕﻮﺻ" },
    { "My Engine Sound", "ﺹﺎﺨﻟﺍ ﻲﺗﻮﺻ" },
    { "Tuning & Paint", "ﻎﺒﺼﻟﺍﻭ ﻞﻳﺪﻌﺘﻟﺍ" },
    { "TUNING", "ﻞﻳﺪﻌﺘﻟﺍ" },
    { "Paint", "ﻎﺒﺼﻟﺍ" },
    { "PAINT", "ﻎﺒﺼﻟﺍ" },
    { "Tint Vehicle", "ﺓﺭﺎﻴﺴﻟﺍ ﻞﻴﻠﻈﺗ" },
    { "Hazard Lights", "ﺮﺸﻠﻔﻟﺍ" },
    { "Vehicle God Mode", "ﺭﺮﻀﺘﺗ ﺎﻣ ﺓﺭﺎﻴﺳ" },
    { "Repair & Wash Vehicle", "ﻞﻴﺴﻏﻭ ﺢﻴﻠﺼﺗ" },
    { "Max Upgrade Current Vehicle", "ﻞﻣﺎﻛ ﻞﻳﺪﻌﺗ" },
    { "Speed Boost (L3)", "(L3) ﺔﻋﺮﺴﻟﺍ ﺖﺳﻮﺑ" },
    { "Cruise Control", "ﺔﻋﺮﺴﻟﺍ ﺖﺒﺜﻣ" },
    { "Change your character.", "ﻚﺘﻴﺼﺨﺷ ﺮﻴﻏ" },
    { "Change how you walk.", "ﻚﻴﺸﻣ ﺔﻘﻳﺮﻃ ﺮﻴﻏ" },
    { "Close menu. Sticks move, L1/R1 down/up, Circle exits.", "ﺝﻭﺮﺧ ﺓﺮﺋﺍﺩ ،ﻲﺼﻌﻟﺎﺑ ﻙﺮﺣﻭ ﺔﻤﺋﺎﻘﻟﺍ ﺮﻜﺳ" },
    { "Invulnerable to bullets, falls, and explosions.", "ﺔﺤﻴﻄﻟﺍﻭ ﺹﺎﺻﺮﻟﺍ ﻚﻴﻓ ﺮﺛﺄﻳ ﺎﻣ" },
    { "Clear and lock wanted level at zero.", "ﺓﺩﺭﺎﻄﻤﻟﺍ ﻊﻨﻤﻳﻭ ﺔﻃﺮﺸﻟﺍ ﻞﻴﺸﻳ" },
    { "Grants all Story Mode weapons with full ammo.", "ﺔﻠﻣﺎﻛ ﺓﺮﻴﺧﺫ ﻊﻣ ﺔﺤﻠﺳﻷﺍ ﻞﻛ" },
    { "Hold R2 to fire continuously.", "ﺮﻤﺘﺴﻤﻟﺍ ﻲﻣﺮﻠﻟ R2 ﻰﻠﻋ ﺖﺒﺛ" },
    { "Shoot anywhere to teleport to impact.", "ﻪﻟ ﻞﻘﺘﻨﺗ ﻥﺎﻜﻣ ﻱﺃ ﻡﺭﺍ" },
    { "Shoot an entity to delete it.", "ﻪﻓﺬﺤﺗ ﻥﺎﺸﻋ ﻲﺸﻟﺍ ﻡﺭﺍ" },
    { "Every shot throws a random vehicle.", "ﺓﺭﺎﻴﺳ ﻊﻠﻄﺗ ﺔﻴﻣﺭ ﻞﻛ ﻊﻣ" },
    { "Black tint on all windows.", "ﺯﺍﺰﻘﻟﺍ ﻞﻜﻟ ﺩﻮﺳﺃ ﻞﻴﻠﻈﺗ" },
    { "Parked cars are locked. Break in and hotwire.", "ﺎﻬﺤﺘﻔﺗ ﻡﺯﻻ ،ﺔﻠﻔﻘﻣ ﺕﺍﺭﺎﻴﺴﻟﺍ" },
    { "Hold L1 while driving to drift.", "ﻂﻴﺤﻔﺘﻠﻟ ﻕﻮﺴﺗ ﺖﻧﺃﻭ L1 ﻰﻠﻋ ﺖﺒﺛ" },
    { "Flames with pop sounds.", "ﺕﺎﻘﻃ ﺕﻮﺻ ﻊﻣ ﺭﺎﻧ" },
    { "While popping, hold X for fire.", "ﺭﺎﻨﻠﻟ X ﻰﻠﻋ ﺖﺒﺛ ﺔﻔﺘﻔﺘﻟﺍ ﺖﻗﻭ" },
    { "Small speed HUD while driving.", "ﺔﻋﺮﺴﻠﻟ ﺮﻴﻐﺻ ﺩﺍﺪﻋ" },
    { "Racing style HUD.", "ﺕﺎﻗﺎﺒﺳ ﻞﻜﺸﺑ ﺩﺍﺪﻋ" },
    { "Press R3 to jump.", "ﺰﻔﻘﻠﻟ R3 ﻂﻐﺿﺍ" },
    { "Browse and spawn vehicles by class.", "ﻉﻮﻨﻟﺍ ﺐﺴﺣ ﺕﺍﺭﺎﻴﺴﻟﺍ ﻊﻠﻃﻭ ﺮﺘﺧﺍ" },
    { "Plays your engine.wav file.", "engine.wav ﻒﻠﻣ ﻞﻐﺸﻳ" },
    { "Change how the car sounds.", "ﺓﺭﺎﻴﺴﻟﺍ ﺕﻮﺻ ﺮﻴﻏ" },
    { "Parts, color and plate.", "ﺔﺣﻮﻠﻟﺍﻭ ﻥﻮﻠﻟﺍﻭ ﻊﻄﻘﻟﺍ" },
    { "Warning flashers.", "ﺔﻳﺮﻳﺬﺤﺘﻟﺍ ﺕﺍﺭﺎﺷﻹﺍ" },
    { "Press L3 while driving for instant speed.", "ﺔﻋﺮﺴﺑ ﻕﻼﻄﻧﻼﻟ L3 ﻂﻐﺿﺍ" },
    { "X locks your speed, X again releases it.", "ﻲﻐﻠﺗ ﺔﻴﻧﺎﺛ ﺓﺮﻣ X ﻭ ﺔﻋﺮﺴﻟﺍ ﺖﺒﺜﺗ X" },
    { "Current vehicle, or the last one you used.", "ﺓﺪﺣﻭ ﺮﺧﺁ ﻭﺃ ﺔﻴﻟﺎﺤﻟﺍ ﻚﺗﺭﺎﻴﺳ" },
    { "Prevents flying through windshield.", "ﺯﺍﺰﻘﻟﺍ ﻦﻣ ﻥﺍﺮﻴﻄﻟﺍ ﻊﻨﻤﻳ" },
    { "In any vehicle list press Right twice to add.", "ﺔﻓﺎﺿﻺﻟ ﻦﻴﺗﺮﻣ ﻦﻴﻤﻳ ﻂﻐﺿﺍ" },
    { "Warps to your active map marker.", "ﺔﻄﻳﺮﺨﻟﺍ ﺔﻣﻼﻌﻟ ﻚﻠﻘﻨﻳ" },
    { "Removes cars, people, cops and objects around you.", "ﻚﻟﻮﺣ ﺔﻃﺮﺸﻟﺍﻭ ﺱﺎﻨﻟﺍﻭ ﺕﺍﺭﺎﻴﺴﻟﺍ ﺢﺴﻤﻳ" },
    { "All weather types.", "ﺀﺍﻮﺟﻷﺍ ﻉﺍﻮﻧﺃ ﻞﻛ" },
    { "Change the car color.", "ﺓﺭﺎﻴﺴﻟﺍ ﻥﻮﻟ ﺮﻴﻏ" },
    { "Not available for this car.", "ﺓﺭﺎﻴﺴﻟﺍ ﻱﺬﻬﻟ ﺮﻓﻮﺘﻣ ﺮﻴﻏ" },
    { "Add turbo.", "ﻮﺑﺮﻴﺗ ﺐﻛﺭ" },
    { "Press X to change.", "ﺮﻴﻴﻐﺘﻠﻟ X ﻂﻐﺿﺍ" },
    { "Experimental. X tries the next type.", "ﻲﻟﺎﺘﻟﺍ ﻉﻮﻨﻟﺍ ﺏﺮﺠﻳ X ،ﻲﺒﻳﺮﺠﺗ" },
    { "Works only on some cars.", "ﻂﻘﻓ ﺕﺍﺭﺎﻴﺴﻟﺍ ﺾﻌﺑ ﻰﻠﻋ ﻞﻐﺘﺸﻳ" },
    { "Remove the plate text.", "ﺔﺣﻮﻠﻟﺍ ﺔﺑﺎﺘﻛ ﺢﺴﻤﻳ" },
    { "Keep your options for next time.", "ﺔﻳﺎﺠﻟﺍ ﺓﺮﻤﻠﻟ ﻚﺗﺍﺭﺎﻴﺧ ﻆﻔﺤﻳ" },
    { "God mode, wanted level, speed, cash.", "ﺱﻮﻠﻔﻟﺍﻭ ﺔﻋﺮﺴﻟﺍﻭ ﺔﻃﺮﺸﻟﺍﻭ ﺩﻮﻠﺨﻟﺍ" },
    { "All weapons, infinite ammo, fun guns.", "ﺓﺮﻴﺧﺬﻟﺍﻭ ﺔﺤﻠﺳﻷﺍ" },
    { "Spawner, upgrades, boost, rainbow.", "ﺎﻬﻠﻳﺪﻌﺗﻭ ﺕﺍﺭﺎﻴﺴﻟﺍ ﻊﻴﻠﻄﺗ" },
    { "Your saved vehicles.", "ﺔﻇﻮﻔﺤﻤﻟﺍ ﻚﺗﺍﺭﺎﻴﺳ" },
    { "Waypoint and preset locations.", "ﺓﺰﻫﺎﺠﻟﺍ ﻦﻛﺎﻣﻷﺍﻭ ﺔﻣﻼﻌﻟﺍ" },
    { "Weather, time, gravity, blackout.", "ﺔﻴﺑﺫﺎﺠﻟﺍﻭ ﺖﻗﻮﻟﺍﻭ ﺀﺍﻮﺟﻷﺍ" },
    { "Drift, flames, speedometers.", "ﺕﺍﺩﺍﺪﻌﻟﺍﻭ ﺭﺎﻨﻟﺍﻭ ﻂﻴﺤﻔﺘﻟﺍ" },
    { "Keybinds and reset.", "ﻂﺒﻀﻟﺍ ﺓﺩﺎﻋﺇﻭ ﺭﺍﺭﺯﻷﺍ" },
    { "D-Pad: Navigate | X: Select | O: Back", "ﻉﻮﺟﺭ O ،ﺭﺎﻴﺘﺧﺍ X ،ﻞﻘﻨﺗ ﻢﻬﺳﻷﺍ" },
    { "Launch Control", "ﻢﻜﺤﺘﻟﺍ ﻕﻼﻃﺇ" },
    { "Superman", "ﻥﺎﻣﺮﺑﻮﺳ" },
    { "Open / Close Doors", "ﺏﺍﻮﺑﻷﺍ ﻞﻔﻗﻭ ﺢﺘﻓ" },
    { "Open / Close Hood", "ﺕﻮﺒﻜﻟﺍ ﻞﻔﻗﻭ ﺢﺘﻓ" },
    { "Open / Close Trunk", "ﺔﻄﻨﺸﻟﺍ ﻞﻔﻗﻭ ﺢﺘﻓ" },
    { "Stopped: hold L2+R2, then release L2.", "L2 ﻚﻓ ﻢﺛ R2 ﻭ L2 ﺖﺒﺛ ﻒﻗﺍﻭ ﺖﻧﺃﻭ" },
    { "On foot, press Circle to throw things.", "ﺓﺮﺋﺍﺩ ﻂﻐﺿﺍ ﻚﻠﺟﺭ ﻰﻠﻋ" },
    { "Your current or last car.", "ﺓﺪﺣﻭ ﺮﺧﺁ ﻭﺃ ﺔﻴﻟﺎﺤﻟﺍ ﻚﺗﺭﺎﻴﺳ" },
    { "Camera Lock (R1)", "(R1) ﻖﺤﻠﺗ ﺎﻣ ﺍﺮﻴﻣﺎﻜﻟﺍ" },
    { "Hold R1: the camera stops chasing the car.", "ﺓﺭﺎﻴﺴﻟﺍ ﻖﺤﻠﺗ ﺎﻣ ﺍﺮﻴﻣﺎﻜﻟﺍﻭ R1 ﺖﺒﺛ" },
    { "Help Messages", "ﺕﺎﻤﻴﻠﻌﺘﻟﺍ ﻞﺋﺎﺳﺭ" },
    { "Small instructions when you turn a script on.", "ﺖﺑﺮﻜﺴﻟﺍ ﻞﻴﻐﺸﺗ ﺪﻨﻋ ﺓﺮﻴﻐﺻ ﺕﺎﻤﻴﻠﻌﺗ" },
    { "Remove Bumpers", "ﻦﻴﻣﺍﺪﺼﻟﺍ ﻞﻴﺷ" },
    { "Stock Bumpers", "ﺕﺎﻣﺍﺪﺼﻟﺍ ﻊﺟﺭ" },
    { "Needs the mksr carcols files.", "carcols ﺕﺎﻔﻠﻣ ﺝﺎﺘﺤﻳ" },
    { "Puts the original bumpers back.", "ﺔﻴﻠﺻﻷﺍ ﺕﺎﻣﺍﺪﺼﻟﺍ ﻊﺟﺮﻳ" },
    { "Remove Front Bumper", "ﻲﻣﺎﻣﻷﺍ ﻡﺍﺪﺼﻟﺍ ﻞﻴﺷ" },
    { "Remove Rear Bumper", "ﻲﻔﻠﺨﻟﺍ ﻡﺍﺪﺼﻟﺍ ﻞﻴﺷ" },
    { "Headlight Control", "ﺭﻮﻨﻟﺎﺑ ﻢﻜﺤﺘﻟﺍ" },
    { "Right: low/high beam. Hold Right: off.", "ﺀﺎﻔﻃﺈﻠﻟ ﻖﻠﻋ ،ﻲﻟﺎﻋ ﻭﺃ ﻂﺳﻭ :ﻦﻴﻤﻳ" },
    { "Spawn by Name", "ﺓﺭﺎﻴﺴﻟﺍ ﻢﺳﺍ ﺐﺘﻛﺍ" },
    { "Type the car name, for example: adder", "adder ﻞﺜﻣ ﻱﺰﻴﻠﺠﻧﺈﻟﺎﺑ ﻢﺳﻻﺍ ﺐﺘﻛﺍ" },
    { "Check for Update", "ﺚﻳﺪﺤﺘﻟﺍ ﻦﻣ ﻖﻘﺤﺗ" },
    { "Needs an internet connection.", "ﺖﻧﺮﺘﻧﺈﻟﺎﺑ ﻝﺎﺼﺗﺍ ﺝﺎﺘﺤﻳ" },
    { "Clean World", "ﻢﻟﺎﻌﻟﺍ ﻒﻴﻈﻨﺗ" },
    { "Delete Vehicle", "ﺓﺭﺎﻴﺴﻟﺍ ﻑﺬﺣ" },
    { "Rainbow Paint", "ﺓﺮﻴﻐﺘﻣ ﻥﺍﻮﻟﺃ" },
    { "Seatbelt", "ﻥﺎﻣﻷﺍ ﻡﺍﺰﺣ" },
    { "No Vehicle Gravity", "ﺔﻴﺑﺫﺎﺟ ﻥﻭﺪﺑ" },
    { "Shift Drift", "ﻂﻴﺤﻔﺘﻟﺍ" },
    { "Exhaust & Pops", "ﺔﻔﺘﻔﺗﻭ ﺭﺎﻧ" },
    { "Flames on X", "ﺲﻛﺇ ﺭﺰﺑ ﺭﺎﻨﻟﺍ" },
    { "Speedometer", "ﺩﺍﺪﻌﻟﺍ" },
    { "MotorFest Speedo", "ﻱﺮﺋﺍﺩ ﺩﺍﺪﻋ" },
    { "Car Jump", "ﺓﺭﺎﻴﺴﻟﺍ ﺰﻔﻗ" },
    { "Spawn Inside Vehicle", "ﺀﺎﻋﺪﺘﺳﻻﺍ ﺪﻌﺑ ﺐﻛﺭﺍ" },
    { "Spawn Max Upgraded", "ﺔﻟﺪﻌﻣ ﺀﺎﻋﺪﺘﺳﺍ" },
    { "Delete Previous Spawned", "ﺔﻘﺑﺎﺴﻟﺍ ﻑﺬﺣ" },
    { "Super", "ﺮﺑﻮﺳ" },
    { "Sports", "ﺔﻴﺿﺎﻳﺭ" },
    { "Sports Classics", "ﺔﻴﺿﺎﻳﺭ ﺔﻴﻜﻴﺳﻼﻛ" },
    { "Muscle", "ﺔﻴﻠﻀﻋ" },
    { "Off-Road", "ﺮﺑ" },
    { "SUVs", "ﻲﻋﺎﺑﺭ ﻊﻓﺩ" },
    { "Sedans", "ﻥﺍﺪﻴﺳ" },
    { "Coupes", "ﻪﻴﺑﻮﻛ" },
    { "Compacts", "ﺓﺮﻴﻐﺻ" },
    { "Motorcycles", "ﺕﺎﺑﺎﺑﺩ" },
    { "Cycles", "ﻞﻛﺎﻴﺳ" },
    { "Vans", "ﺕﺎﻧﺎﻓ" },
    { "Emergency", "ﺉﺭﺍﻮﻃ" },
    { "Military", "ﺔﻳﺮﻜﺴﻋ" },
    { "Commercial", "ﺔﻳﺭﺎﺠﺗ" },
    { "Industrial", "ﺔﻴﻋﺎﻨﺻ" },
    { "Service", "ﺕﺎﻣﺪﺧ" },
    { "Utility", "ﺕﺍﻭﺩﺃ" },
    { "Planes", "ﺕﺍﺭﺎﻴﻃ" },
    { "Helicopters", "ﺮﺘﺑﻮﻜﻴﻠﻫ" },
    { "Boats", "ﺏﺭﺍﻮﻗ" },
    { "Teleport to Waypoint", "ﺔﻣﻼﻌﻠﻟ" },
    { "Step Forward (+5m)", "ﻡﺎﻣﻸﻟ ﺓﻮﻄﺧ" },
    { "Advance +1 Hour", "ﺔﻋﺎﺳ ﺓﺩﺎﻳﺯ" },
    { "Weather", "ﻮﺠﻟﺍ" },
    { "WEATHER", "ﻮﺠﻟﺍ" },
    { "Traffic", "ﺔﻤﺣﺰﻟﺍ" },
    { "Freeze Time", "ﺖﻗﻮﻟﺍ ﺪﻴﻤﺠﺗ" },
    { "World Blackout", "ﺭﺍﻮﻧﻷﺍ ﻲﻔﻃ" },
    { "Gravity Level", "ﺔﻴﺑﺫﺎﺠﻟﺍ" },
    { "Time Scale", "ﺖﻗﻮﻟﺍ ﺔﻋﺮﺳ" },
    { "Save Settings", "ﺕﺍﺩﺍﺪﻋﻹﺍ ﻆﻔﺣ" },
    { "Reset All Mods", "ﻂﺒﻀﻟﺍ ﺓﺩﺎﻋﺇ" },
    { "Open Keybind", "ﺢﺘﻔﻟﺍ ﺭﺯ" },
    { "Turbo", "ﻮﺑﺮﻴﺗ" },
    { "Xenon Lights", "ﻥﻮﻨﻳﺯ" },
    { "Window Tint", "ﻞﻴﻠﻈﺗ" },
    { "Clear Plate", "ﺔﺣﻮﻠﻟﺍ ﺔﺑﺎﺘﻛ ﺢﺴﻣ" },
    { "Front Bumper", "ﻲﻣﺎﻣﻷﺍ ﻡﺍﺪﺼﻟﺍ" },
    { "Rear Bumper", "ﻲﻔﻠﺨﻟﺍ ﻡﺍﺪﺼﻟﺍ" },
};

const char* Translate(const char* text) {
    if (!g_state.language || !text) return text;
    for (const Word& w : kArabic) {
        const char* a = w.en;
        const char* b = text;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return w.ar;
    }
    return text;
}

void DrawText(const char* text, float x, float y, float scale, Color color, int font, bool center, bool right_align) {
    text = Translate(text);
    HUD::SET_TEXT_FONT(font);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(color.r, color.g, color.b, color.a);
    HUD::SET_TEXT_CENTRE(center);
    HUD::SET_TEXT_RIGHT_JUSTIFY(right_align);
    HUD::SET_TEXT_WRAP(0.0f, right_align ? x : 1.0f);
    HUD::SET_TEXT_DROP_SHADOW();
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
}

void Toast(const char* msg) {
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(msg);
    HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, false);
}

SubmenuId g_frame_menu{};
SubmenuId g_last_left{};        // only the last section left keeps its cursor

void OpenSubmenu(SubmenuId id) {
    g_saved[static_cast<int>(g_state.current_menu)] = g_state.option_index;
    if (g_state.history_depth < 8) {
        g_state.history[g_state.history_depth++] = g_state.current_menu;
    }
    g_state.current_menu = id;
    g_state.option_index = (id == g_last_left) ? g_saved[static_cast<int>(id)] : 0;
    // Consume the press so a row drawn later this frame cannot also fire.
    g_state.just_pressed_select = false;
    g_state.just_pressed_left   = false;
    g_state.just_pressed_right  = false;
}

void GoBack() {
    if (g_state.history_depth > 0) {
        g_saved[static_cast<int>(g_state.current_menu)] = g_state.option_index;
        g_last_left = g_state.current_menu;
        g_state.current_menu = g_state.history[--g_state.history_depth];
        g_state.option_index = g_saved[static_cast<int>(g_state.current_menu)];
    } else {
        g_state.current_menu = SubmenuId::Closed;
    }
}

void BeginFrame(const char* title, const char* subtitle) {
    g_frame_menu       = g_state.current_menu;
    g_current_title    = title;
    g_current_subtitle = subtitle;
    g_active_desc      = nullptr;
    g_state.option_count = 0;
}

void EndFrame(const char* active_desc) {
    if (g_state.current_menu == g_frame_menu && g_state.option_count > 0 && g_state.option_index >= g_state.option_count) {
        g_state.option_index = g_state.option_count - 1;
    }

    const Theme& t = ActiveTheme();

    if (g_state.theme_index == 0) {
        DrawGradient(kMenuX, kHeaderY, kMenuWidth, kHeaderH, 245);
    } else {
        DrawRect(kMenuX, kHeaderY, kMenuWidth, kHeaderH, t.accent);
    }
    DrawText("mksr / AlRuwaili",
             kMenuX, kHeaderY - 0.026f, 0.62f, t.header_text, 7, true, false);

    const float sub_y = kHeaderY + (kHeaderH * 0.5f) + (kSubBarH * 0.5f);
    DrawRect(kMenuX, sub_y, kMenuWidth, kSubBarH, {10, 10, 12, 235});
    DrawText(g_current_subtitle ? g_current_subtitle : "",
             kMenuX - (kMenuWidth * 0.47f), sub_y - 0.012f, 0.30f, t.accent, 0, false, false);

    char counter[32];
    const int shown_idx = (g_state.option_count > 0) ? (g_state.option_index + 1) : 0;
    std::snprintf(counter, sizeof(counter), "%d / %d", shown_idx, g_state.option_count);
    DrawText(counter, kMenuX + (kMenuWidth * 0.47f), sub_y - 0.012f, 0.30f, t.text, 0, false, true);

    const int visible_rows = (g_state.option_count < g_state.max_visible) ? g_state.option_count : g_state.max_visible;
    const float footer_y = kHeaderY + (kHeaderH * 0.5f) + kSubBarH + (static_cast<float>(visible_rows) * kRowH) + (kSubBarH * 0.5f);
    const char* desc_text = active_desc ? active_desc : (g_active_desc ? g_active_desc : "D-Pad: Navigate | X: Select | O: Back");
    DrawRect(kMenuX, footer_y, kMenuWidth, kSubBarH, {10, 10, 12, 235});
    DrawText(desc_text, kMenuX - (kMenuWidth * 0.47f), footer_y - 0.012f, 0.27f, {205, 205, 205, 255}, 0, false, false);
}

bool Option(const char* label, const char* desc) {
    const bool selected = DrawBaseRow(label, nullptr, {255, 255, 255, 255}, desc);
    return selected && g_state.just_pressed_select;
}

bool Toggle(const char* label, bool& value, const char* desc) {
    const Color col = value ? Color{70, 225, 120, 255} : Color{230, 80, 80, 255};
    const bool selected = DrawBaseRow(label, value ? "[ON]" : "[OFF]", col, desc);
    if (selected && (g_state.just_pressed_select || g_state.just_pressed_left || g_state.just_pressed_right)) {
        value = !value;
        return true;
    }
    return false;
}

bool IntSlider(const char* label, int& value, int min_v, int max_v, int step, const char* desc) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "< %d >", value);
    const bool selected = DrawBaseRow(label, buf, ActiveTheme().accent, desc);
    if (!selected) return false;

    if (g_state.just_pressed_left) {
        value = (value - step < min_v) ? max_v : (value - step);
        return true;
    }
    if (g_state.just_pressed_right || g_state.just_pressed_select) {
        value = (value + step > max_v) ? min_v : (value + step);
        return true;
    }
    return false;
}

bool ListOption(const char* label, const char* const* items, int count, int& index, const char* desc) {
    if (count <= 0) return false;
    if (index < 0 || index >= count) index = 0;

    char buf[64];
    std::snprintf(buf, sizeof(buf), "< %s >", items[index]);
    const bool selected = DrawBaseRow(label, buf, ActiveTheme().accent, desc);
    if (!selected) return false;

    if (g_state.just_pressed_left) {
        index = (index - 1 + count) % count;
        return true;
    }
    if (g_state.just_pressed_right || g_state.just_pressed_select) {
        index = (index + 1) % count;
        return true;
    }
    return false;
}

bool SubmenuLink(const char* label, SubmenuId target, const char* desc) {
    const bool selected = DrawBaseRow(label, ">>", ActiveTheme().accent, desc);
    if (selected && g_state.just_pressed_select) {
        OpenSubmenu(target);
        return true;
    }
    return false;
}

void Tick() {
    // No menu on loading screens, black screens or character switching.
    if (Natives::Invoker::Invoke<bool>(0xDCE42B3C644D1A4EULL) ||
        Natives::Invoker::Invoke<bool>(0x15CCE8886267624FULL) ||
        Natives::Invoker::Invoke<bool>(0x3555462DB47B7AB1ULL)) {
        g_state.current_menu = SubmenuId::Closed;
        return;
    }
    HandleNavigationInput();
    if (g_state.current_menu != SubmenuId::Closed) {
        Features::RenderMenu();
    }
}

} // namespace MenuUI
 
