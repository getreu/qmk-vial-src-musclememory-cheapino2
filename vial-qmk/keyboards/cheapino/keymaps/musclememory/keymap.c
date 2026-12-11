#include QMK_KEYBOARD_H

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
 * ambiguity at all. LT()/tap-dance versions of this were tried first and
 * were unreliable specifically because [FN] (OSL(_L4)) is a genuine
 * one-shot: tapping it and releasing before pressing the gate key clears
 * the one-shot's bookkeeping synchronously on that press, before a
 * deferred tap-hold/tap-dance resolution ever gets a chance to run --
 * confirmed by instrumented hardware tracing. A plain MO() has no such
 * deferral (dispatches synchronously on both press and release), so it
 * sidesteps the race entirely. Trade-off: tapping either key (instead of
 * holding) does nothing.
 */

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
 * EEPROM INITIALIZATION
 * Runs once, only when the EEPROM is reset (first flash or QK_CLEAR_EEPROM).
 * Seeds a moderate white instead of QMK's built-in bright red default.
 */
void eeconfig_init_user(void) {
    rgblight_mode_noeeprom(RGBLIGHT_MODE_STATIC_LIGHT);
    rgblight_sethsv(COLOR_WHITE);
    eeconfig_update_user(0);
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
 *
 * TAP DANCE DEFINITION
 *
 */
// Numpad arithmetic keys.  (The Compose key used to be TD_CMENU here; since
// v1.7.0 it is the plain layer-tap COMPOSE_KEY, see below.)
enum { TD_KP_PLUS, TD_KP_MINUS, TD_KP_DOT, TD_KP_0 };

static bool kp_0_held = false;
static bool kp_peql_held = false;

void td_kp_0_finished(tap_dance_state_t *state, void *user_data) {
    if (state->pressed) {
        if (state->count == 1) {
            kp_peql_held = true;
            register_code(KC_PEQL);
        } else {
            kp_0_held = true;
            register_code(KC_KP_0);
        }
    } else {
        tap_code(KC_KP_0);
    }
}

void td_kp_0_reset(tap_dance_state_t *state, void *user_data) {
    if (kp_peql_held) {
        unregister_code(KC_PEQL);
        kp_peql_held = false;
    }
    if (kp_0_held) {
        unregister_code(KC_KP_0);
        kp_0_held = false;
    }
}

static bool kp_dot_held = false;
static bool kp_pcmm_held = false;

void td_kp_dot_finished(tap_dance_state_t *state, void *user_data) {
    if (state->pressed) {
        if (state->count == 1) {
            kp_pcmm_held = true;
            register_code(KC_PCMM);
        } else {
            kp_dot_held = true;
            register_code(KC_KP_DOT);
        }
    } else {
        tap_code(KC_KP_DOT);
    }
}

void td_kp_dot_reset(tap_dance_state_t *state, void *user_data) {
    if (kp_pcmm_held) {
        unregister_code(KC_PCMM);
        kp_pcmm_held = false;
    }
    if (kp_dot_held) {
        unregister_code(KC_KP_DOT);
        kp_dot_held = false;
    }
}

static bool kp_minus_held = false;
static bool kp_psls_held = false;

void td_kp_minus_finished(tap_dance_state_t *state, void *user_data) {
    if (state->pressed) {
        if (state->count == 1) {
            kp_psls_held = true;
            register_code(KC_PSLS);
        } else {
            kp_minus_held = true;
            register_code(KC_KP_MINUS);
        }
    } else {
        tap_code(KC_KP_MINUS);
    }
}

void td_kp_minus_reset(tap_dance_state_t *state, void *user_data) {
    if (kp_psls_held) {
        unregister_code(KC_PSLS);
        kp_psls_held = false;
    }
    if (kp_minus_held) {
        unregister_code(KC_KP_MINUS);
        kp_minus_held = false;
    }
}

static bool kp_plus_held = false;
static bool kp_past_held = false;

void td_kp_plus_finished(tap_dance_state_t *state, void *user_data) {
    if (state->pressed) {
        if (state->count == 1) {
            kp_past_held = true;
            register_code(KC_PAST);
        } else {
            kp_plus_held = true;
            register_code(KC_KP_PLUS);
        }
    } else {
        tap_code(KC_KP_PLUS);
    }
}

void td_kp_plus_reset(tap_dance_state_t *state, void *user_data) {
    if (kp_past_held) {
        unregister_code(KC_PAST);
        kp_past_held = false;
    }
    if (kp_plus_held) {
        unregister_code(KC_KP_PLUS);
        kp_plus_held = false;
    }
}

/**
 * COMPOSE KEY (right outer thumb)
 * - Base layer: tap = KC_APP (Compose), hold = numpad (_L2) while held.
 * - Other layers: pressing it returns to the base layer (layer_clear()),
 *   see process_record_user().
 *
 * v1.7.0: a plain layer-tap instead of the former TD_CMENU tap dance.  With
 * the double-tap numpad lock gone, a tap dance only added latency: it waited
 * out its whole 350 ms term after every tap in case a second tap followed.
 * A layer-tap sends the tap on release.  HOLD_ON_OTHER_KEY_PRESS for this key
 * (get_hold_on_other_key_press() below) keeps the tap dance's behaviour of
 * choosing the numpad as soon as another key is pressed while it is down.
 * Releasing it always switches _L2 off, even when a higher layer such as _L3
 * was raised meanwhile (the bug td_cmenu_momentary_l2 used to work around).
 */
#define COMPOSE_KEY LT(_L2, KC_APP)

tap_dance_action_t tap_dance_actions[] = {
    [TD_KP_PLUS]  = ACTION_TAP_DANCE_FN_ADVANCED(NULL, td_kp_plus_finished, td_kp_plus_reset),
    [TD_KP_MINUS] = ACTION_TAP_DANCE_FN_ADVANCED(NULL, td_kp_minus_finished, td_kp_minus_reset),
    [TD_KP_DOT]   = ACTION_TAP_DANCE_FN_ADVANCED(NULL, td_kp_dot_finished, td_kp_dot_reset),
    [TD_KP_0]     = ACTION_TAP_DANCE_FN_ADVANCED(NULL, td_kp_0_finished, td_kp_0_reset)
};

// PER-KEY TAPPING TERM
// Dynamically adjusts the tapping term.
// Uses the global TAPPING_TERM from keyboard.json/config.h as the baseline.
uint16_t get_tapping_term(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        // Relaxed hold window for the Compose key (Menu / momentary L2)
        case COMPOSE_KEY:
            return 350;

        // Slightly more buffer for thumb-based layer taps (optional)
        case LT(_L6, KC_ESC):
        case MT(MOD_LGUI, KC_SPC):
        case MT(MOD_LGUI, KC_ENT):
        case LT(_L5, KC_BSPC):
            return 250;

        // Everything else: any tap-hold key whose matrix position carries a
        // hand ('L'/'R') in chordal_hold_layout gets HOME_ROW_MOD_TERM,
        // regardless of which layer redefines it there (e.g. _L3's [F]
        // position is LCTL_T(KC_TAB), _L2's is LALT_T(KC_NUM_LOCK) -- both
        // still that same matrix position).  Checking position instead of
        // keycode means this can't silently miss a layer's own variant.
        // Thumb/center positions ('*') fall through to TAPPING_TERM.
        //
        // Tap dances are excluded even though e.g. the numpad's TD_KP_PLUS/
        // MINUS/DOT/0 sit on 'R' positions: process_tap_dance.c also calls
        // get_tapping_term() to time its own inter-tap window, which has
        // nothing to do with chordal hold's opposite-hands decision. Without
        // this check those four keys would (and did) inherit
        // HOME_ROW_MOD_TERM and turn noticeably sluggish.
        default:
#ifdef HOME_ROW_MOD_OPPOSITE_HAND_ONLY
            if (!IS_QK_TAP_DANCE(keycode) &&
                chordal_hold_handedness(record->event.key) != '*') {
                return HOME_ROW_MOD_TERM;
            }
#endif
            // Fall back to TAPPING_TERM from config.h.  (This used to be a
            // hardcoded 200 under a comment claiming it was a fallback.)
            return TAPPING_TERM;
    }
}


// Compose key only: another key pressed while it is down selects the hold
// (numpad) at once, like the former tap dance did when interrupted.
bool get_hold_on_other_key_press(uint16_t keycode, keyrecord_t *record) {
    return keycode == COMPOSE_KEY;
}

/**
 *
 * POST-PROCESSING: post_process_record_user
 * Logic that runs AFTER a key press is handled.
 * Specifically used to clear layers (return to base) after a Tap-Hold key is tapped.
 *
 */
void post_process_record_user(uint16_t keycode, keyrecord_t *record) {
    // Return to the base layer when the layer-tap thumb key was tapped.
    if (!record->event.pressed && record->tap.count > 0) {
        switch (keycode) {
            case LT(_L6, KC_NO):
                layer_clear(); // Reset to Base Layer
                break;
        }
    }
}

/**
 * Underglow HUE/SATURATION/VALUE keys are handled here instead of by QMK:
 *  - HUE/SAT change the base layer colour only (persisted to EEPROM).
 *  - VALUE changes the common brightness offset of ALL layers (persisted
 *    in the user EEPROM dword), unless that would saturate any layer.
 * Layer colours are never written to rgblight's EEPROM.
 */
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    // Compose key on any layer but the base layer: return to the base layer
    // and swallow the key (press and its release) instead of tap/hold.
    static bool compose_swallowed = false;
    if (keycode == COMPOSE_KEY) {
        if (record->event.pressed && get_highest_layer(layer_state) != _BASE) {
            compose_swallowed = true;
            layer_clear();
            return false;
        }
        if (!record->event.pressed && compose_swallowed) {
            compose_swallowed = false;
            return false;
        }
        return true;
    }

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
 * KEYMAP DATA
 * The matrix definition for each layer.
 */
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {

[_BASE] = LAYOUT(
    KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_MUTE, KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,
    LSFT_T(KC_A), RALT_T(KC_S), LT(_L3, KC_D), LCTL_T(KC_F), LALT_T(KC_G), LALT_T(KC_H), RCTL_T(KC_J), LT(_L3, KC_K), RALT_T(KC_L), RSFT_T(KC_SCLN),
    KC_Z,    KC_X,    KC_C,    RGUI_T(KC_V), KC_B,    KC_N,    RGUI_T(KC_M), KC_COMM, KC_DOT,  KC_SLSH,
    OSL(_L4), LT(_L6, KC_ESC), MT(MOD_LGUI, KC_SPC), MT(MOD_LGUI, KC_ENT), LT(_L5, KC_BSPC), COMPOSE_KEY
),

// _L1 is intentionally unused and kept only to preserve layer numbering:
// renumbering would invalidate the published .vil and every Vial screenshot.
[_L1] = LAYOUT(
    KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
    KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
    KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
    KC_TRNS, LT(_L6, KC_NO), KC_TRNS,           KC_TRNS, KC_TRNS, KC_TRNS
),

[_L2] = LAYOUT(
    KC_TRNS,        KC_TRNS,        KC_TRNS,         KC_TRNS,        KC_TRNS, KC_TRNS, TD(TD_KP_PLUS),      KC_KP_7,         KC_KP_8,          KC_KP_9,         TD(TD_KP_0),
    KC_TRNS,        KC_TRNS,        KC_TRNS,         KC_TRNS,        KC_TRNS,         LALT_T(KC_NUM_LOCK), RCTL_T(KC_KP_4), LT(_L3, KC_KP_5), RALT_T(KC_KP_6), RSFT_T(KC_PENT),
    KC_TRNS,        KC_TRNS,        KC_TRNS,         KC_TRNS,        KC_TRNS,         TD(TD_KP_MINUS),     RGUI_T(KC_KP_1), KC_KP_2,          KC_KP_3,         TD(TD_KP_DOT),
    KC_TRNS, LT(_L6, KC_NO), KC_TRNS,           KC_TRNS, KC_TRNS, KC_TRNS
),

[_L3] = LAYOUT(
    KC_1,           KC_2,           KC_3,             KC_4,           KC_5,  KC_TRNS,  KC_6,            KC_7,            KC_8,          KC_9,            KC_0,
    LSFT_T(KC_ESC), RALT_T(KC_INS), LT(_L3,KC_DEL),   LCTL_T(KC_TAB), LALT_T(KC_BSPC), LALT_T(KC_LEFT), RCTL_T(KC_DOWN), LT(_L3,KC_UP), RALT_T(KC_RGHT), RSFT_T(KC_ENT),
    KC_GRV,         KC_MINS,        KC_EQL,           RGUI_T(KC_LBRC), KC_RBRC,        KC_BSLS,         RGUI_T(KC_QUOT), KC_COMM,       KC_DOT,          KC_SLSH,
    KC_TRNS, LT(_L6, KC_NO), KC_TRNS,           KC_TRNS, KC_TRNS, KC_TRNS
),

[_L4] = LAYOUT(
    KC_F1,          KC_F2,          KC_F3,   KC_F4,           KC_F5,   QK_REBOOT, KC_F6,          KC_F7,          KC_F8,   KC_F9,          KC_F10,
    LSFT_T(KC_F11), RALT_T(KC_F12), KC_F13,  LCTL_T(KC_F14),  LALT_T(KC_F15),     LALT_T(KC_F16), RCTL_T(KC_F17), KC_F18,  RALT_T(KC_F19), RSFT_T(KC_F20),
    KC_F21,         KC_F22,         KC_F23,  RGUI_T(KC_F24),  KC_NO,              KC_NO,          RGUI_T(KC_NO),  KC_NO,   KC_NO,          KC_NO,
    KC_TRNS, MO(_L7), KC_TRNS,           KC_TRNS, MO(_L7), KC_TRNS
),

[_L5] = LAYOUT(
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,    KC_NO,  KC_HOME, KC_INS,  KC_DEL,  KC_END,  KC_BSPC,
    KC_ESC,  KC_INS,  KC_DEL,  KC_TAB,  KC_BSPC,          KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, KC_ENT,
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,            KC_NO,   KC_PGDN, KC_PGUP, KC_NO,   KC_NO,
    KC_TRNS, LT(_L6, KC_NO), KC_TRNS,           KC_TRNS, KC_TRNS, KC_TRNS
),

[_L6] = LAYOUT(
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,  KC_NO,  KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,
    MS_BTN5, MS_BTN1, MS_BTN3, MS_BTN2, MS_BTN4,          MS_LEFT, MS_DOWN, MS_UP,   MS_RGHT, MS_BTN1,
    KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO,            MS_WHLL, MS_WHLD, MS_WHLU, MS_WHLR, KC_NO,
    KC_TRNS, LT(_L6, KC_NO), KC_TRNS,           KC_TRNS, KC_TRNS, KC_TRNS
),

[_L7] = LAYOUT(
    QK_BOOT,   QK_CLEAR_EEPROM, QK_UNDERGLOW_VALUE_DOWN, QK_UNDERGLOW_VALUE_UP, QK_UNDERGLOW_TOGGLE, KC_NO,   KC_NO,   KC_BRID, KC_BRIU, KC_NO, KC_NO,
    QK_REBOOT, QK_UNDERGLOW_SATURATION_DOWN,         QK_UNDERGLOW_HUE_DOWN, QK_UNDERGLOW_HUE_UP, QK_UNDERGLOW_SATURATION_UP,          KC_MUTE, KC_VOLD, KC_VOLU, KC_NO, KC_NO,
    KC_NO,     KC_NO,           KC_NO,   KC_NO,   KC_NO,            KC_MPLY, KC_MPRV, KC_MNXT, KC_NO, KC_NO,
    KC_TRNS, LT(_L6, KC_NO), KC_TRNS,           KC_TRNS, KC_TRNS, KC_TRNS
)
};

/**
 * ENCODER
 * fix_encoder_action() in cheapino.c injects the rotation events; without a
 * consumer they were discarded.  Index 0 is the only encoder.  Volume
 * everywhere, brightness on the system layer.  KC_TRNS on every other layer
 * falls through to the base layer's volume binding.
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

/**
 * COMBOS (v1.7.0)
 * A middle thumb key plus a home-row key of the same hand, mirrored:
 *
 *   [Esc] + [A]   /   [Backspace] + [;]    Caps Lock
 *   [Esc] + [S]   /   [Backspace] + [L]    toggle numpad layer (_L2)
 *   [Esc] + [D]   /   [Backspace] + [K]    toggle symbol layer (_L3)
 *
 * The same chord again toggles the layer off.  COMBO_ONLY_FROM_LAYER 0
 * (config.h) matches the chord keys against the base layer, so the chords
 * work identically on every layer -- e.g. on _L3 the [K] position holds
 * LT(_L3, KC_UP), on _L2 the [L] position RALT_T(KC_KP_6).
 *
 * (v1.6.0's V+Esc, M+Backspace and Comma+Dot chords were removed.)
 */
const uint16_t PROGMEM combo_caps_l[] = { LT(_L6, KC_ESC), LSFT_T(KC_A), COMBO_END };
const uint16_t PROGMEM combo_npad_l[] = { LT(_L6, KC_ESC), RALT_T(KC_S), COMBO_END };
const uint16_t PROGMEM combo_symb_l[] = { LT(_L6, KC_ESC), LT(_L3, KC_D), COMBO_END };
const uint16_t PROGMEM combo_caps_r[] = { LT(_L5, KC_BSPC), RSFT_T(KC_SCLN), COMBO_END };
const uint16_t PROGMEM combo_npad_r[] = { LT(_L5, KC_BSPC), RALT_T(KC_L), COMBO_END };
const uint16_t PROGMEM combo_symb_r[] = { LT(_L5, KC_BSPC), LT(_L3, KC_K), COMBO_END };

combo_t key_combos[] = {
    COMBO(combo_caps_l, KC_CAPS),
    COMBO(combo_npad_l, TG(_L2)),
    COMBO(combo_symb_l, TG(_L3)),
    COMBO(combo_caps_r, KC_CAPS),
    COMBO(combo_npad_r, TG(_L2)),
    COMBO(combo_symb_r, TG(_L3))
};
