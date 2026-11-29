#pragma once

// What a new player starts with: the game as it plays on a PSP, drawn with
// what a PC has. Only the picture and its smoothness change; gameplay
// features stay off until the player turns them on. settings.ini keeps a
// player's own choices, so this reaches only new players and reset settings.

#include "settings/settings.hpp"

namespace mgs {

inline void settings_defaults(portablekit::settings::Settings &values) {
    using namespace portablekit::settings;
    values.fullscreen = true;
    values.aspect = Aspect::Fill;
    values.interpolation_lead_percent = 100u;
#if defined(MGS_WEAR)
    // A watch: a small screen, a small GPU and a battery. The PSP's own
    // resolution, no multisampling and the game's 30 frames as they are.
    values.internal_scale = 1u;
    values.msaa = 1u;
    values.anisotropy = 2u;
    values.detail_distance_percent = 100u;
    values.frame_rate = FrameRate::Fps30;
#elif defined(__ANDROID__)
    // A phone: twice the PSP's resolution looks sharp on its screen, and 60
    // frames a second keeps the game thread clear of a 120 Hz display's work.
    values.internal_scale = 2u;
    values.msaa = 2u;
    values.anisotropy = 4u;
    values.detail_distance_percent = 100u;
    values.frame_rate = FrameRate::Fps60;
#else
    values.internal_scale = 0u;  // the window's own size
    values.msaa = 4u;
    values.anisotropy = 16u;
    values.detail_distance_percent = 200u;
    values.frame_rate = FrameRate::Display;
#endif
}

} // namespace mgs
