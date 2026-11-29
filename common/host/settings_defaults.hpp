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
#if defined(__ANDROID__)
    // Turning the phone or the watch turns the camera, as the PSP's own
    // nub cannot; the menu turns it off.
    values.gyro_camera = true;
    // A drag across the screen's height turns the camera a full turn: a
    // thumb's short swipe is enough to look round.
    values.touch_camera_speed = 360.0f;
#endif
#if defined(MGS_WEAR)
    // A watch: a small screen, a small GPU and a battery. Draw about 180
    // lines (320x180 for the 16:9 picture, whatever the face shows of it) and
    // scale them up, with no multisampling or anisotropic filtering, and the
    // game's 30 frames as they are.
    values.internal_scale = 1u;
    values.render_percent = 100u;
    values.max_lines = 180u;
    values.msaa = 1u;
    values.anisotropy = 1u;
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
