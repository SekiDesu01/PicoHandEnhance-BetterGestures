#pragma once

// PICO's shell opens the menu when a palm-facing fist opens again, and recenters when the
// fist is held. It ignores pinches. This gate hides real closed hands from the shell and
// presents a deliberate open-hand pinch as that fist instead. Pure logic (host-testable).

namespace qmenu {

// A pinch must be held this long with the hand open before the menu sees it.
inline constexpr float kConfirmSeconds = 0.35f;
// Of middle/ring/little, this many curled means the hand is closing, not pinching.
inline constexpr int kClosedFingerCount = 2;
// Shortest signal sent to the shell, so a quick pinch is not missed.
inline constexpr float kMinSignalSeconds = 0.30f;

struct MenuPinchGate {
    enum class Phase {
        kIdle,      // not pinching
        kOutside,   // pinch began while the palm was not facing the user
        kPending,   // palm-facing pinch waiting to be confirmed
        kAccepted,  // deliberate menu pinch; held until released
        kBlocked,   // closed hand; ignored until the pinch is released
    };

    struct Result {
        bool  allow_click;
        float max_strength;  // upper bound for every published pinch/click strength
        bool  closed_hand;   // palm-facing closed hand: also hide menu and fist status
        bool  menu_pinch;    // report the shell's fist signal, and no click
    };

    Phase phase = Phase::kIdle;
    float held_s = 0.0f;
    float signal_left_s = 0.0f;

    Result update(bool palm_facing, bool pinching, int curled_fingers, float dt) {
        const bool closed = curled_fingers >= kClosedFingerCount;

        if (!pinching) {
            phase = Phase::kIdle;
            held_s = 0.0f;
        } else if (phase != Phase::kBlocked && phase != Phase::kAccepted) {
            if (!palm_facing) {
                phase = Phase::kOutside;
                held_s = 0.0f;
            } else if (closed || phase == Phase::kOutside) {
                phase = Phase::kBlocked;
            } else {
                if (phase == Phase::kPending && dt > 0.0f) held_s += dt;
                phase = (held_s >= kConfirmSeconds) ? Phase::kAccepted : Phase::kPending;
            }
        }

        const bool holding = phase == Phase::kAccepted;
        if (holding || signal_left_s > 0.0f) {
            // A new signal starts the minimum-length timer; it keeps running after release.
            if (holding && held_s >= 0.0f) {
                signal_left_s = kMinSignalSeconds;
                held_s = -1.0f;  // timer already started for this pinch
            }
            if (dt > 0.0f) signal_left_s -= dt;
            if (holding || signal_left_s > 0.0f) return {false, 0.0f, false, true};
        }

        const bool closed_hand = palm_facing && closed;
        switch (phase) {
            case Phase::kOutside:
                // Outside stays untouched only while the palm is still turned away.
                return {true, 1.0f, false, false};
            case Phase::kBlocked:
                return {false, 0.0f, closed_hand, false};
            case Phase::kPending:
                return {false, 0.5f, false, false};
            case Phase::kAccepted:  // handled above
            case Phase::kIdle:
                break;
        }
        // Approaching pinch: partial feedback only when the hand is open.
        return {true, !palm_facing ? 1.0f : (closed ? 0.0f : 0.5f), closed_hand, false};
    }
};

}  // namespace qmenu
