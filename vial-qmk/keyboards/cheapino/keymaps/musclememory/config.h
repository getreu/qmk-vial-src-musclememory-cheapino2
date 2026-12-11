/* SPDX-License-Identifier: GPL-2.0-or-later */

#pragma once

// Short combo window so combo-member keys that are also tap-hold keys
// (Esc/Backspace, the mouse-layer/nav-layer triggers, and the home-row
// mods A S D / K L ;) aren't buffered long enough to make their own hold
// noticeably sluggish. Defaults to TAPPING_TERM (200ms) otherwise.
// Same fix already applied to the vial keymap's config.h.
#define COMBO_TERM 50

// Match chord keys against the base layer only, so the v1.7.0 toggle
// chords (Esc/Backspace + home row) work unchanged from every layer, and
// in particular switch a toggled layer off again.
#define COMBO_ONLY_FROM_LAYER 0

// Per-key hold-on-other-key-press, enabled only for the Compose key
// LT(_L2, KC_APP); see get_hold_on_other_key_press() in keymap.c.
#define HOLD_ON_OTHER_KEY_PRESS_PER_KEY
