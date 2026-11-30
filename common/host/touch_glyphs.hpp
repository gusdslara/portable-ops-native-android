#pragma once

// The on-screen controls show what each button does in the game now
// (GameProfile::touch_glyphs): a fist for the punch, a pistol once a gun is
// out, a crouch that becomes a dive while Snake runs. The state comes from
// the player's own work, read where the game reads its input (player_input in
// camera.hpp), so it is the game's view of the frame just played.

#include "input/touch_glyph.hpp"
#include "portablekit/hle_extension.hpp"
#include "psprecomp/runtime.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>

namespace mgs::touch_glyphs {

// Written by the game thread, read by the renderer's.
inline std::atomic<bool> running{false};
inline std::atomic<bool> armed{false};

// The movement strength at +0x730 is 0 standing, 128 at the smallest tilt the
// game takes and 255 at full tilt (analog_stalk.hpp). Snake runs above the
// stalk threshold; a run is what turns Cross into the dive.
constexpr std::uint32_t kRunStrength = 200u;

// Where the game keeps the equipped weapon: per player, a word that is 0
// with nothing equipped. Found on a US 1.02 save by equipping and holstering
// (TRACE_EQUIP below); 0 means not known for this build, and Square shows
// the punch.
inline std::uint32_t weapon_offset = 0u;

// When the player's input step last ran (steady clock, milliseconds). It
// runs every frame Snake can be moved; the title and pause menus, briefings
// and the screens between missions stop it, and they answer only the D-pad.
inline std::atomic<std::int64_t> played_at{0};

inline std::int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// GameProfile::stick_moves_dpad: the on-screen stick presses the D-pad too
// once the player's input step has not run for a few frames.
inline bool stick_moves_dpad() { return now_ms() - played_at.load(std::memory_order_relaxed) > 200; }

inline void update(psprecomp::GuestMemory &memory, std::uint32_t player) {
    if (!memory.contains(player, 0xc00u)) return;
    played_at.store(now_ms(), std::memory_order_relaxed);
    running.store(memory.load16(player + 0x730u) >= kRunStrength, std::memory_order_relaxed);
    if (weapon_offset != 0u) armed.store(memory.load32(player + weapon_offset) != 0u, std::memory_order_relaxed);
    // <prefix>_TRACE_EQUIP: every word of the player's work that changed
    // since the last frame the face buttons were idle, for finding the
    // equipped weapon (equip and holster with the weapon window, then compare).
    static const bool trace = portablekit::hle_extension::env("TRACE_EQUIP") != nullptr;
    if (!trace) return;
    static std::uint32_t last_player = 0u;
    static std::uint32_t words[0x300]{};
    static std::uint32_t frame = 0u;
    ++frame;
    if (last_player != player) {
        last_player = player;
        for (std::uint32_t i = 0; i < 0x300u; ++i) words[i] = memory.load32(player + i * 4u);
        std::cout << "[equip] player 0x" << std::hex << player << std::dec << std::endl;
        return;
    }
    // The stick and the camera move many words; only report a word that
    // changed and then held its new value for half a second.
    static std::uint32_t pending[0x300]{};
    static std::uint32_t since[0x300]{};
    for (std::uint32_t i = 0; i < 0x300u; ++i) {
        const std::uint32_t now = memory.load32(player + i * 4u);
        if (now == words[i]) {
            since[i] = 0u;
            continue;
        }
        if (since[i] == 0u || pending[i] != now) {
            pending[i] = now;
            since[i] = frame;
            continue;
        }
        if (frame - since[i] < 30u) continue;
        std::cout << "[equip] +0x" << std::hex << i * 4u << ": 0x" << words[i] << " -> 0x" << now << std::dec << std::endl;
        words[i] = now;
        since[i] = 0u;
    }
}

// The glyphs, by input::touch::Control (Triangle, Circle, Cross, Square, L,
// R, Start, Select, Menu). Checked in PO on a phone (US 1.02, the prison):
// Cross crouches (the game's own tutorial says so) and dives while running,
// R holds the first-person view, Start pauses. Square attacks (a punch
// bare-handed, the equipped weapon otherwise), Circle is CQC and Triangle the
// action button (doors, ladders, the Fulton). L and Select did nothing
// visible there, so they keep their PSP names rather than a guessed icon.
inline void glyphs(portablekit::input::touch::Glyphs &out) {
    using portablekit::input::touch::Glyph;
    out[0] = Glyph::Action;
    out[1] = Glyph::Grab;
    out[2] = running.load(std::memory_order_relaxed) ? Glyph::Dive : Glyph::Crouch;
    out[3] = armed.load(std::memory_order_relaxed) ? Glyph::Shoot : Glyph::Punch;
    out[4] = Glyph::Symbol;
    out[5] = Glyph::Look;
    out[6] = Glyph::Pause;
    out[7] = Glyph::Symbol;
    out[8] = Glyph::Menu;
}

} // namespace mgs::touch_glyphs
