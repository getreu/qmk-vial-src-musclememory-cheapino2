// Copyright 2024 (@getreu)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#ifdef VIAL_COMBO_ENABLE
#include "vial.h"
#include "dynamic_keymap.h"
#endif

#ifdef VIAL_TAP_DANCE_ENABLE
#include "vial.h"
#include "dynamic_keymap.h"
#endif

/**
 * VIAL-OPTIMIZED KEYMAP FOR CHEAPINO
 *
 * This is a Vial-friendly version based on the musclememory keymap.
 * Tap dance and combos are configured via Vial's dynamic system.
 * Default values are loaded on EEPROM reset via eeconfig_init_user().
 */

/**
 * RGBLIGHT CONFIGURATION & STORAGE
 * Capture and restore dynamic color from EEPROM.
 */
// Define a custom structure to group HSV values
typedef struct {
    uint8_t h;
    uint8_t s;
    uint8_t v;
} custom_hsv_t;
static custom_hsv_t old_color;  // base-layer colour: h/s as set by the user, v = base nominal brightness

// GLOBAL BRIGHTNESS
// Every layer colour has its own nominal V (the COLOR_* defines; for the
// base layer the V persisted in rgblight's EEPROM).  The underglow VALUE
// keys add one common signed offset to ALL of them, persisted in the
// user EEPROM dword:  V_shown = nominal_V + bright_offset.
// A step is applied to all layers together, or not at all if it would
// saturate any of them (above 255 or below 1).  HUE/SATURATION keys only
// change the base layer colour.
#define BRIGHT_STEP 2
// Nominal V of the base layer.  Fixed, like the other layers' nominals, so
// all layers look equally bright; only its hue/saturation are user-chosen.
// (Older firmware persisted a much lower V, e.g. the default white's 5.)
#define BASE_V 10
// Nominal V of the non-base layers (_L2.._L7); keep in sync with COLOR_*.
#define LAYER_NOMINALS 12, 10, 15, 10, 10, 10
static int16_t bright_offset = 0;

static bool bright_offset_ok(int16_t off) {
    static const uint8_t nom[] = { LAYER_NOMINALS };
    for (uint8_t i = 0; i < sizeof(nom); i++) {
        int16_t v = nom[i] + off;
        if (v < 1 || v > 255) return false;
    }
    int16_t b = old_color.v + off;
    return b >= 1 && b <= 255;
}

static uint8_t scale_v(uint8_t v) {
    int16_t r = (int16_t)v + bright_offset;
    if (r < 1)   r = 1;
    if (r > 255) r = 255;
    return (uint8_t)r;
}
static void set_layer_color(uint8_t h, uint8_t s, uint8_t v) {
    rgblight_sethsv_noeeprom(h, s, scale_v(v));
}
#define LAYER_COLOR(...) set_layer_color(__VA_ARGS__)

/**
 * LAYER DEFINITIONS
 */
enum layers { _BASE = 0, _L1, _L2, _L3, _L4, _L5, _L6, _L7 };

/**
 * _L4's SYSTEM-LAYER GATE (middle thumb keys)
 *
 * Both are plain MO(_L7) -- immediate press/release, no tap-hold/tap-dance
 * ambiguity at all. A Vial dynamic Tap Dance version (TD 7/TD 8) was tried
 * first and was unreliable specifically because [FN] (OSL(_L4)) is a
 * genuine one-shot: tapping it and releasing before pressing the gate key
 * clears the one-shot's bookkeeping synchronously on that press, before a
 * deferred tap-dance resolution ever gets a chance to run -- confirmed by
 * instrumented hardware tracing. A plain MO() has no such deferral, so it
 * sidesteps the race entirely. Trade-off: tapping either key (instead of
 * holding) does nothing -- but it's now expressible purely via the Vial
 * GUI's keycode picker ("Momentary Layer 7"), no custom code required.
 */

#if defined(VIAL_COMBO_ENABLE) || defined(VIAL_TAP_DANCE_ENABLE)
static void vial_seed_dynamic_defaults(void);

// eeconfig_init_via_user() is a patch to this vial-qmk checkout's
// quantum/via.c (not upstream -- see the comment there), called once
// right after eeconfig_init_via() wipes the dynamic keymap, from BOTH of
// its call sites: via_init()'s automatic check at boot (keyed to BUILD_ID,
// which changes every rebuild) and Vial GUI's "Reset EEPROM" button
// (id_eeprom_reset), which never reboots and so gives a boot-time-only
// check nothing to observe. Hooking the wipe itself, rather than inferring
// it indirectly, is what makes this correct for both triggers without
// also firing on a plain power cycle where nothing was wiped -- which
// would stomp any combo/tap-dance customised live in Vial since.
void eeconfig_init_via_user(void) {
    vial_seed_dynamic_defaults();
}
#endif

/**
 * COLOR DEFINITIONS
 */
#define COLOR_YELLOW    42, 170, 10
#define COLOR_GREEN     85, 255, 10
#define COLOR_CYAN      140, 200, 10
#define COLOR_LAVENDER  210, 130, 15
#define COLOR_RED       0, 255, 12
#define COLOR_PINK      230, 170, 10
// Slight warm bias (not pure hue=0/sat=0) to counteract the cool/blue cast
// cheap WS2812 LEDs show at very low brightness -- confirmed on real v2
// hardware 2026-11-12.
#define COLOR_WHITE     0, 0, BASE_V

/**
 * Initialize RGB color capture
 */
void keyboard_post_init_user(void) {
    // Force static light, so that an animation mode stored in EEPROM cannot
    // fight the per-layer colours in layer_state_set_user().
    rgblight_mode_noeeprom(RGBLIGHT_MODE_STATIC_LIGHT);

    // Seed the base layer colour from the persisted RGB settings.  Without
    // this, old_color stays {0,0,0} and the base layer goes dark the first
    // time we return to it.
    old_color.h = rgblight_get_hue();
    old_color.s = rgblight_get_sat();
    old_color.v = BASE_V;
    {
        int16_t off = (int16_t)(uint16_t)eeconfig_read_user();
        bright_offset = bright_offset_ok(off) ? off : 0;
    }
}

/**
 * LAYER VISUAL FEEDBACK
 * Changes RGB color based on active layer
 */
// True while the LED shows the base colour (set by the default branch
// below).  Starts false so the boot-time LED animation is never mistaken
// for the base colour.
static bool base_color_shown = false;

layer_state_t layer_state_set_user(layer_state_t state) {
    uint8_t layer = get_highest_layer(state);
    bool    base  = layer < _L2;
    // Leaving the base colour: take over whatever it really shows, so
    // old_color is the last base colour even if it was changed by other
    // means than the HUE/SAT keys below (e.g. Vial's Lighting tab).  V
    // stays BASE_V; brightness is the global offset's job.
    if (base_color_shown && !base) {
        old_color.h = rgblight_get_hue();
        old_color.s = rgblight_get_sat();
    }
    base_color_shown = base;
    switch (layer) {
        case _L2:
            LAYER_COLOR(COLOR_RED);
            break;
        case _L3:
            LAYER_COLOR(COLOR_CYAN);
            break;
        case _L4:
            LAYER_COLOR(COLOR_LAVENDER);
            break;
        case _L5:
            LAYER_COLOR(COLOR_YELLOW);
            break;
        case _L6:
            LAYER_COLOR(COLOR_GREEN);
            break;
        case _L7:
            LAYER_COLOR(COLOR_PINK);
            break;
        default:
            // Base layer: user colour at global brightness
            set_layer_color(old_color.h, old_color.s, old_color.v);
            break;
    }
    return state;
}

/**
 * Underglow HUE/SATURATION/VALUE keys are handled here instead of by QMK:
 *  - HUE/SAT change the base layer colour only (persisted to EEPROM).
 *  - VALUE changes the common brightness offset of ALL layers (persisted
 *    in the user EEPROM dword), unless that would saturate any layer.
 * Layer colours are never written to rgblight's EEPROM.
 */
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        case QK_UNDERGLOW_HUE_UP:
        case QK_UNDERGLOW_HUE_DOWN:
        case QK_UNDERGLOW_SATURATION_UP:
        case QK_UNDERGLOW_SATURATION_DOWN:
        case QK_UNDERGLOW_VALUE_UP:
        case QK_UNDERGLOW_VALUE_DOWN:
            if (record->event.pressed) {
                int16_t n;
                switch (keycode) {
                    case QK_UNDERGLOW_HUE_UP:   old_color.h += RGBLIGHT_HUE_STEP; break;
                    case QK_UNDERGLOW_HUE_DOWN: old_color.h -= RGBLIGHT_HUE_STEP; break;
                    case QK_UNDERGLOW_SATURATION_UP:
                        n = old_color.s + RGBLIGHT_SAT_STEP;
                        old_color.s = n > 255 ? 255 : n;
                        break;
                    case QK_UNDERGLOW_SATURATION_DOWN:
                        n = old_color.s - RGBLIGHT_SAT_STEP;
                        old_color.s = n < 0 ? 0 : n;
                        break;
                    case QK_UNDERGLOW_VALUE_UP:
                        n = bright_offset + BRIGHT_STEP;
                        if (bright_offset_ok(n)) {
                            bright_offset = n;
                            eeconfig_update_user((uint32_t)(uint16_t)bright_offset);
                        }
                        break;
                    default:
                        n = bright_offset - BRIGHT_STEP;
                        if (bright_offset_ok(n)) {
                            bright_offset = n;
                            eeconfig_update_user((uint32_t)(uint16_t)bright_offset);
                        }
                        break;
                }
                // Persist base h/s to rgblight's EEPROM (nominal V), then
                // preview the base colour at global brightness.  These keys
                // live on _L7: re-applying the active layer colour here
                // would immediately repaint the pink _L7 indicator, so the
                // base colour being chosen would never be visible.  The
                // next layer change re-applies the layer colour as usual.
                rgblight_sethsv(old_color.h, old_color.s, old_color.v);
                set_layer_color(old_color.h, old_color.s, old_color.v);
            }
            return false;
    }
    return true;
}

/**
 * Set Default Combos, Tap Dances and Encoder Map -- the Vial-dynamic
 * counterpart of a static musclememory keymap. Called both from
 * eeconfig_init_user() (classic EEPROM reset: first flash or QK_CLEAR_EEPROM)
 * and from keyboard_post_init_user() (repairing a wipe that via_init() just
 * did on its own, independently of classic eeconfig -- see vial_needs_reseed
 * above), so that either trigger leaves Vial's combos/tap-dances/encoder map
 * matching this source rather than stale or blank.
 */
#if defined(VIAL_COMBO_ENABLE) || defined(VIAL_TAP_DANCE_ENABLE)
static void vial_seed_dynamic_defaults(void) {
#ifdef VIAL_COMBO_ENABLE
    // 2. Load Dynamic Combos (These write to EEPROM)
    vial_combo_entry_t combo = {0};

    // v1.7.0: a middle thumb key plus a home-row key of the same hand,
    // mirrored (same as the musclememory keymap's key_combos[]):
    //   [Esc] + [A]  /  [Backspace] + [;]   Caps Lock
    //   [Esc] + [S]  /  [Backspace] + [L]   toggle numpad layer (_L2)
    //   [Esc] + [D]  /  [Backspace] + [K]   toggle symbol layer (_L3)
    // The same chord again toggles the layer off; COMBO_ONLY_FROM_LAYER 0
    // (config.h) makes the base-layer keycodes below match on every layer.
    // (v1.6.0's V+Esc, M+Backspace and Comma+Dot chords were removed.)
    static const uint16_t combos[][3] = {
        { LT(_L6, KC_ESC),  LSFT_T(KC_A),    KC_CAPS_LOCK },
        { LT(_L6, KC_ESC),  RALT_T(KC_S),    TG(_L2) },
        { LT(_L6, KC_ESC),  LT(_L3, KC_D),   TG(_L3) },
        { LT(_L5, KC_BSPC), RSFT_T(KC_SCLN), KC_CAPS_LOCK },
        { LT(_L5, KC_BSPC), RALT_T(KC_L),    TG(_L2) },
        { LT(_L5, KC_BSPC), LT(_L3, KC_K),   TG(_L3) },
    };
    for (uint8_t i = 0; i < sizeof(combos) / sizeof(combos[0]); i++) {
        combo.input[0] = combos[i][0];
        combo.input[1] = combos[i][1];
        combo.output   = combos[i][2];
        dynamic_keymap_set_combo(i, &combo);
    }

#endif

#ifdef VIAL_TAP_DANCE_ENABLE
    // 4. Load Dynamic Tap Dances
    vial_tap_dance_entry_t td = {0};

    // Excerpt from: void eeconfig_init_user( )
    // TD 0 / TD 1 (right outer thumb, Compose): tap / momentary L2 hold.
    // v1.7.0 dropped the double-tap numpad lock (the Esc+S / Backspace+L
    // chords toggle the numpad instead).  With only on_tap + on_hold set,
    // vial.c resolves a tap on the first release, without waiting for a
    // possible second tap.

    // TD 0: APP / MO(_L2) momentary
    td.on_tap = KC_APP;
    td.on_hold = MO(_L2);           // momentary L2
    td.on_double_tap = KC_NO;
    td.on_tap_hold = KC_NO;
    td.custom_tapping_term = 350;
    dynamic_keymap_set_tap_dance(0, &td);

    // TD 1: TO(0) / MO(_L2) momentary
    td.on_tap = TO(0);
    td.on_hold = MO(_L2);           // momentary L2
    td.on_double_tap = KC_NO;
    td.on_tap_hold = KC_NO;
    td.custom_tapping_term = 350;
    dynamic_keymap_set_tap_dance(1, &td);

    // TD 2: TO(0) / MO(_L6)
    td.on_tap = TO(0); td.on_hold = MO(_L6); td.on_double_tap = KC_NO; td.on_tap_hold = KC_NO;
    td.custom_tapping_term = 350;
    dynamic_keymap_set_tap_dance(2, &td);

    // TD 3: KC_KP_PLUS (tap) / KC_PAST (hold) / KC_KP_PLUS (tap-hold, repeating)
    td.on_tap = KC_KP_PLUS; td.on_hold = KC_PAST; td.on_double_tap = KC_NO; td.on_tap_hold = KC_KP_PLUS;
    td.custom_tapping_term = 200;
    dynamic_keymap_set_tap_dance(3, &td);

    // TD 4: KC_KP_MINUS (tap) / KC_PSLS (hold) / KC_KP_MINUS (tap-hold, repeating)
    td.on_tap = KC_KP_MINUS; td.on_hold = KC_PSLS; td.on_double_tap = KC_NO; td.on_tap_hold = KC_KP_MINUS;
    td.custom_tapping_term = 200;
    dynamic_keymap_set_tap_dance(4, &td);

    // TD 5: KC_KP_DOT (tap) / KC_PCMM (hold) / KC_KP_DOT (tap-hold, repeating)
    td.on_tap = KC_KP_DOT; td.on_hold = KC_PCMM; td.on_double_tap = KC_NO; td.on_tap_hold = KC_KP_DOT;
    td.custom_tapping_term = 200;
    dynamic_keymap_set_tap_dance(5, &td);

    // TD 6: KC_KP_0 (tap) / KC_PEQL (hold) / KC_KP_0 (tap-hold, repeating)
    td.on_tap = KC_KP_0; td.on_hold = KC_PEQL; td.on_double_tap = KC_NO; td.on_tap_hold = KC_KP_0;
    td.custom_tapping_term = 200;
    dynamic_keymap_set_tap_dance(6, &td);
#endif

#ifdef ENCODER_MAP_ENABLE
    // 5. Load Dynamic Encoder Map.  This is the part that actually runs on
    // this keymap -- see the comment on the static encoder_map[] above.
    // Volume everywhere, brightness on _L7, matching musclememory.
    for (uint8_t layer = 0; layer < DYNAMIC_KEYMAP_LAYER_COUNT; layer++) {
        dynamic_keymap_set_encoder(layer, 0, false, KC_TRNS);
        dynamic_keymap_set_encoder(layer, 0, true, KC_TRNS);
    }
    dynamic_keymap_set_encoder(_BASE, 0, false, KC_VOLD);
    dynamic_keymap_set_encoder(_BASE, 0, true, KC_VOLU);
    dynamic_keymap_set_encoder(_L7, 0, false, KC_BRID);
    dynamic_keymap_set_encoder(_L7, 0, true, KC_BRIU);
#endif

    // Finalize the sync
    vial_init();
}

/**
 * EEPROM INITIALIZATION
 * This runs when EEPROM is reset (first flash or reset command). RGB IS
 * seeded here (moderate white, instead of QMK's built-in bright red
 * default): this function only runs once, on EEPROM reset, so it can't
 * fight keyboard_post_init_user(), which only ever reads the persisted
 * colour on every later boot.
 */
void eeconfig_init_user(void) {
    rgblight_mode_noeeprom(RGBLIGHT_MODE_STATIC_LIGHT);
    rgblight_sethsv(COLOR_WHITE);
    eeconfig_update_user(0);
    vial_seed_dynamic_defaults();
}
#endif

/**
 * KEYMAP DATA
 * Layout for each layer
 *
 * Note: Right outer thumb uses TD(0) - configured in eeconfig_init_user() above
 *       Combos are also configured in eeconfig_init_user() to match musclememory defaults
 */
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {

[_BASE] = LAYOUT(
    KC_Q,         KC_W,         KC_E,         KC_R,         KC_T,         KC_MUTE,  KC_Y,         KC_U,         KC_I,         KC_O,         KC_P,
    LSFT_T(KC_A), RALT_T(KC_S), LT(_L3,KC_D), LCTL_T(KC_F), LALT_T(KC_G),           LALT_T(KC_H), RCTL_T(KC_J), LT(_L3,KC_K), RALT_T(KC_L), RSFT_T(KC_SCLN),
    KC_Z,         KC_X,         KC_C,         RGUI_T(KC_V), KC_B,                   KC_N,         RGUI_T(KC_M), KC_COMM,      KC_DOT,       KC_SLSH,
    OSL(_L4),     LT(_L6,KC_ESC), LGUI_T(KC_SPC),                                   LGUI_T(KC_ENT), LT(_L5,KC_BSPC), TD(0)
),

[_L1] = LAYOUT(
    KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
    KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
    KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
    KC_TRNS, KC_TRNS, KC_TRNS,                     KC_TRNS, KC_TRNS, KC_TRNS
),

[_L2] = LAYOUT(
    KC_TRNS,        KC_TRNS,        KC_TRNS,         KC_TRNS,        KC_TRNS, KC_TRNS, TD(3),              KC_KP_7,         KC_KP_8,          KC_KP_9,         TD(6),
    KC_TRNS,        KC_TRNS,        KC_TRNS,         KC_TRNS,        KC_TRNS,         LALT_T(KC_NUM_LOCK), RCTL_T(KC_KP_4), LT(_L3, KC_KP_5), RALT_T(KC_KP_6), RSFT_T(KC_PENT),
    KC_TRNS,        KC_TRNS,        KC_TRNS,         KC_TRNS,        KC_TRNS,         TD(4),               RGUI_T(KC_KP_1), KC_KP_2,          KC_KP_3,         TD(5),
    KC_TRNS, TD(2), KC_TRNS,                              KC_TRNS, KC_TRNS, TD(1)
),

[_L3] = LAYOUT(
    KC_1,           KC_2,           KC_3,             KC_4,           KC_5,  KC_TRNS,  KC_6,            KC_7,            KC_8,          KC_9,            KC_0,
    LSFT_T(KC_ESC), RALT_T(KC_INS), LT(_L3,KC_DEL),   LCTL_T(KC_TAB), LALT_T(KC_BSPC), LALT_T(KC_LEFT), RCTL_T(KC_DOWN), LT(_L3,KC_UP), RALT_T(KC_RGHT), RSFT_T(KC_ENT),
    KC_GRV,         KC_MINS,        KC_EQL,           RGUI_T(KC_LBRC), KC_RBRC,        KC_BSLS,         RGUI_T(KC_QUOT), KC_COMM,       KC_DOT,          KC_SLSH,
    KC_TRNS, TD(2), KC_TRNS,                              KC_TRNS, KC_TRNS, TD(1)
),

[_L4] = LAYOUT(
    KC_F1,          KC_F2,          KC_F3,   KC_F4,           KC_F5,   QK_REBOOT, KC_F6,          KC_F7,          KC_F8,   KC_F9,          KC_F10,
    LSFT_T(KC_F11), RALT_T(KC_F12), KC_F13,  LCTL_T(KC_F14),  LALT_T(KC_F15),     LALT_T(KC_F16), RCTL_T(KC_F17), KC_F18,  RALT_T(KC_F19), RSFT_T(KC_F20),
    KC_F21,         KC_F22,         KC_F23,  RGUI_T(KC_F24),  KC_NO,              KC_NO,          RGUI_T(KC_NO),  KC_NO,   KC_NO,          KC_NO,
    KC_TRNS, MO(_L7), KC_TRNS,                              KC_TRNS, MO(_L7), TD(1)
),

[_L5] = LAYOUT(
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,    KC_NO,  KC_HOME, KC_INS,  KC_DEL,  KC_END,  KC_BSPC,
    KC_ESC,  KC_INS,  KC_DEL,  KC_TAB,  KC_BSPC,          KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, KC_ENT,
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,            KC_NO,   KC_PGDN, KC_PGUP, KC_NO,   KC_NO,
    KC_TRNS, TD(2), KC_TRNS,                              KC_TRNS, KC_TRNS, TD(1)
),

[_L6] = LAYOUT(
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,  KC_NO,  KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,
    MS_BTN5, MS_BTN1, MS_BTN3, MS_BTN2, MS_BTN4,        MS_LEFT, MS_DOWN, MS_UP,   MS_RGHT, MS_BTN1,
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,          MS_WHLL, MS_WHLD, MS_WHLU, MS_WHLR, KC_NO,
    KC_TRNS, TD(2), KC_TRNS,                            KC_TRNS, KC_TRNS, TD(1)
),

[_L7] = LAYOUT(
    QK_BOOT,   QK_CLEAR_EEPROM, QK_UNDERGLOW_VALUE_DOWN, QK_UNDERGLOW_VALUE_UP, QK_UNDERGLOW_TOGGLE, KC_NO, KC_NO,   KC_BRID, KC_BRIU, KC_NO, KC_NO,
    QK_REBOOT, QK_UNDERGLOW_SATURATION_DOWN,         QK_UNDERGLOW_HUE_DOWN, QK_UNDERGLOW_HUE_UP, QK_UNDERGLOW_SATURATION_UP,        KC_MUTE, KC_VOLD, KC_VOLU, KC_NO, KC_NO,
    KC_NO,     KC_NO,           KC_NO,   KC_NO,   KC_NO,          KC_MPLY, KC_MPRV, KC_MNXT, KC_NO, KC_NO,
    KC_TRNS, TD(2), KC_TRNS,                                    KC_TRNS, KC_TRNS, TD(1)
)
};

/**
 * ENCODER
 * Static factory-default map, same as musclememory. On this keymap it is
 * NOT what actually runs: with VIAL_ENABLE, quantum/dynamic_keymap.c
 * installs a strong keycode_at_encodermap_location() that reads
 * exclusively from EEPROM, bypassing this array at runtime entirely. It is
 * still required to exist (keymap_introspection.c's raw accessor indexes
 * it unconditionally whenever ENCODER_MAP_ENABLE is on) and is what a
 * fresh Vial GUI "factory defaults" view would show. The values that
 * actually take effect are seeded into EEPROM below, in
 * eeconfig_init_user().
 */
#if defined(ENCODER_MAP_ENABLE)
const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][2] = {
    [_BASE] = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [_L1]   = { ENCODER_CCW_CW(KC_TRNS, KC_TRNS) },
    [_L2]   = { ENCODER_CCW_CW(KC_TRNS, KC_TRNS) },
    [_L3]   = { ENCODER_CCW_CW(KC_TRNS, KC_TRNS) },
    [_L4]   = { ENCODER_CCW_CW(KC_TRNS, KC_TRNS) },
    [_L5]   = { ENCODER_CCW_CW(KC_TRNS, KC_TRNS) },
    [_L6]   = { ENCODER_CCW_CW(KC_TRNS, KC_TRNS) },
    [_L7]   = { ENCODER_CCW_CW(KC_BRID, KC_BRIU) },
};
#endif
