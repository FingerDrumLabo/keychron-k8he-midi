/* Keychron K8 HE (JIS) -- velocity-sensitive MIDI pads.
 *
 * Mac/Win switch:
 *   Mac  -> the stock Mac typing layout, untouched
 *   Win  -> every key is a MIDI pad with velocity
 *
 * How velocity works
 * ------------------
 * Hall-effect switches report how far each key is pressed (0-4.0mm, ~17um steps),
 * so we don't use the keyboard's own on/off actuation for pads at all. Every
 * matrix scan we look at each pad's travel and run our own trigger:
 *
 *   travel
 *     |            ON_TH  ------------x---------  note on, velocity = speed
 *     |                              /
 *     |                            /    speed = distance / time
 *     |   start = rest + START_GAP x
 *     |_________________________/
 *
 * Both crossing times are linearly interpolated between two scans, so the
 * measured time is finer than the scan period. The speed (mm/s) is then mapped
 * to 1-127 on a power curve.
 *
 * Note off happens when the key comes back up past OFF_TH. After a note off we
 * track the lowest point the key reaches, and the next strike is measured from
 * there -- so fast rolls that never fully release still get a real velocity.
 *
 * Pad layout: the 16 pads of one Ableton Drum Rack page,
 * pad 1 = note 36 ... pad 16 = note 51, placed for two hands:
 *
 *     pad 13 14 15 16 = R E W Q      pad  9 10 11 12 = U I O P
 *     pad  5  6  7  8 = F D S A      pad  2  3  4  5 = J K L ;(+)
 *     pad  1          = Space
 *
 * Pad 5 is on both F and ;(+). Every other key is silent. ESC = all notes off,
 * F12 = debug output on/off (see "Debug output" below).
 */

#pragma once

#include QMK_KEYBOARD_H
#include "keychron_common.h"
#include "qmk_midi.h"
#include "analog_matrix.h"
#include <math.h>
#include <ch.h>
#if defined(RGB_MATRIX_ENABLE) && defined(KEYCHRON_RGB_ENABLE)
#    include "backlit_indicator.h"
#endif

/* MIDI_CUSTOM sits in the slot the single MIDI layer used to occupy, and
 * MIDI_FN keeps its own, so a board that already holds a user's layout keeps
 * it. The two new modes are appended, which only moves the macro area. */
enum layers {
    MAC_BASE,
    MAC_FN,
    WIN_BASE,
    WIN_FN,
    MIDI_CUSTOM,
    MIDI_FN,
    MIDI_DRUM,
    MIDI_PIANO,
};

/* Which mode a board with an empty EEPROM comes up in. */
#define MIDI_MODE_DEFAULT MIDI_DRUM

#define FN_MAC  MO(MAC_FN)
#define FN_WIN  MO(WIN_FN)
#define FN_MIDI MO(MIDI_FN)

#define MIDI_PAD_CHANNEL 0 /* 0 = MIDI channel 1 */

enum pad_keycodes {
    PAD_FIRST = SAFE_RANGE,
    PAD_LAST  = PAD_FIRST + 127,
    MIDI_PANIC,
    MIDI_DEBUG,
};

/* Fn+Esc switches modes. It is read straight off the two physical keys rather
 * than through the keymap, so it keeps working even when every key -- Fn and
 * Esc included -- has been turned into a MIDI pad. */
/* Defaults are the K8 HE positions. Other models override these in the
 * keymap's config.h -- the K2 HE has Fn one column to the left. */
#ifndef MODE_KEY_A_ROW
#    define MODE_KEY_A_ROW 5
#endif
#ifndef MODE_KEY_A_COL
#    define MODE_KEY_A_COL 11 /* Fn  */
#endif
#ifndef MODE_KEY_B_ROW
#    define MODE_KEY_B_ROW 0
#endif
#ifndef MODE_KEY_B_COL
#    define MODE_KEY_B_COL 0  /* Esc */
#endif
#define MODE_KEY_DEPTH MM(1.5)
#define MODE_KEY_HOLD  300 /* ms both must be held */

/* Fn+1 / Fn+2 / Fn+3 pick the mode while already in MIDI mode. Read off the
 * physical keys for the same reason Fn+Esc is: in MIDI mode they are pads. */
#ifndef BANK_KEY_ROW
#    define BANK_KEY_ROW 1
#endif
#ifndef BANK_KEY_1_COL
#    define BANK_KEY_1_COL 1
#endif
#ifndef BANK_KEY_2_COL
#    define BANK_KEY_2_COL 2
#endif
#ifndef BANK_KEY_3_COL
#    define BANK_KEY_3_COL 3
#endif
/* Fn+4 does not pick a mode; it turns the typing pass-through on and off. */
#ifndef BANK_KEY_4_COL
#    define BANK_KEY_4_COL 4
#endif

/* N(n) -> the keycode that plays MIDI note n */
#define N(n) (PAD_FIRST + (n))



/* ---- Trigger / velocity tuning --------------------------------------------
 * Travel units: TRAVEL_SCALE (6) per 0.1mm, so 60 = 1.0mm. Full travel is 4.0mm.
 */
#define MM(x) ((int16_t)((x) * 10 * TRAVEL_SCALE))

/* These are the defaults. The settings page (web/layout.html) can change them
 * live over VIA raw HID, and store them in the keyboard. */
/* 1: a key with no note on it types as usual. 0: MIDI mode is an instrument
 * and nothing else -- those keys do nothing at all. Fn+4 flips it. */
#define DEF_PASSTHRU   1

#define DEF_ON_TH     20 /* 0.1mm: note on when the key passes this depth    */
#define DEF_OFF_TH    10 /* 0.1mm: note off when it comes back up past this  */
#define DEF_START_GAP  2 /* 0.1mm: strike starts this far below rest         */
/* Strike speeds, in mm/s. These depend on how big an ADC swing the board gets
 * over the key's travel, so a board whose sensors read a different range needs
 * its own pair -- measure them rather than guessing. */
#ifndef DEF_SPEED_SLOW
#    define DEF_SPEED_SLOW   80 /* mm/s that gives velocity 1   */
#endif
#ifndef DEF_SPEED_FAST
#    define DEF_SPEED_FAST 1100 /* mm/s that gives velocity 127 */
#endif
#define DEF_SPEED_CURVE  60 /* curve x100: below 100 lifts the middle        */
#define DEF_AT_MODE       0 /* 0 off / 1 poly aftertouch / 2 channel pressure / 3 CC1 */

#define DEF_VEL_MIN       1 /* the quietest velocity the pads will send  */
#define DEF_VEL_MAX     127 /* the loudest                               */

/* Per key behaviour, like Type and Mode on a drum controller. */
#define KEY_FLAG_CC     0x01 /* send a control change instead of a note */
#define KEY_FLAG_TOGGLE 0x02 /* each hit flips it on/off instead of gating */

#define VEL_CFG_MAGIC 0x4B3C /* marks a settings block we wrote, in THIS layout */

/* What the settings page shows as the firmware version: 13 = v1.3. Raise it with
 * every release, so the page can tell an older build and offer the update. */
#define MIDI_FW_VERSION 14

typedef struct {
    uint16_t magic;
    uint8_t  on_th;      /* 0.1mm */
    uint8_t  off_th;     /* 0.1mm */
    uint8_t  start_gap;  /* 0.1mm */
    uint16_t speed_slow; /* mm/s  */
    uint16_t speed_fast; /* mm/s  */
    uint8_t  curve;      /* x100  */
    uint8_t  at_mode;    /* what pressing further sends */
    uint8_t  vel_min;    /* velocity range used by keys that have none of their own */
    uint8_t  vel_max;
    uint8_t  passthru;   /* 1: keys with no note on them still type. 0: silent */
    uint8_t  last_mode;  /* the MIDI mode Fn+Esc goes back to, kept across power-off */
} vel_cfg_t;

/* Each key can have its own range, like the per-pad Min/Max on a drum controller.
 * 0 means "use the range above". Stored next to the settings in EEPROM. */
typedef struct {
    vel_cfg_t cfg;
    uint8_t   key_min[MATRIX_ROWS][MATRIX_COLS];
    uint8_t   key_max[MATRIX_ROWS][MATRIX_COLS];
    uint8_t   key_flags[MATRIX_ROWS][MATRIX_COLS];
} vel_store_t;

static uint8_t key_min[MATRIX_ROWS][MATRIX_COLS];
static uint8_t key_max[MATRIX_ROWS][MATRIX_COLS];
static uint8_t key_flags[MATRIX_ROWS][MATRIX_COLS];
static uint8_t key_held[MATRIX_ROWS][MATRIX_COLS];   /* for toggle keys: is it sounding? */

static vel_cfg_t cfg = {
    .magic      = VEL_CFG_MAGIC,
    .on_th      = DEF_ON_TH,
    .off_th     = DEF_OFF_TH,
    .start_gap  = DEF_START_GAP,
    .speed_slow = DEF_SPEED_SLOW,
    .speed_fast = DEF_SPEED_FAST,
    .curve      = DEF_SPEED_CURVE,
    .at_mode    = DEF_AT_MODE,
    .vel_min    = DEF_VEL_MIN,
    .vel_max    = DEF_VEL_MAX,
    .passthru   = DEF_PASSTHRU,
    .last_mode  = 0, /* 0 = none remembered yet: MIDI_MODE_DEFAULT */
};

/* 0.1mm -> travel units */
#define TH(x) ((int16_t)((x) * TRAVEL_SCALE))

static void vel_cfg_sane(void) {
    if (cfg.on_th < 5 || cfg.on_th > 38) cfg.on_th = DEF_ON_TH;
    /* Release must sit above the trigger point. "on - 10" went below zero for a
     * trigger depth under 1.0mm and wrapped to 25mm, which no key ever reaches. */
    if (cfg.off_th < 2 || cfg.off_th >= cfg.on_th) cfg.off_th = cfg.on_th > 12 ? cfg.on_th - 10 : cfg.on_th - 2;
    if (cfg.start_gap < 1 || cfg.start_gap > 10) cfg.start_gap = DEF_START_GAP;
    if (cfg.speed_slow < 5 || cfg.speed_slow > 2000) cfg.speed_slow = DEF_SPEED_SLOW;
    if (cfg.speed_fast <= cfg.speed_slow || cfg.speed_fast > 4000) cfg.speed_fast = DEF_SPEED_FAST;
    if (cfg.curve < 20 || cfg.curve > 300) cfg.curve = DEF_SPEED_CURVE;
    if (cfg.at_mode > 3) cfg.at_mode = DEF_AT_MODE;
    if (cfg.vel_min < 1 || cfg.vel_min > 127) cfg.vel_min = DEF_VEL_MIN;
    if (cfg.vel_max < 1 || cfg.vel_max > 127) cfg.vel_max = DEF_VEL_MAX;
    if (cfg.passthru > 1) cfg.passthru = DEF_PASSTHRU;
    if (cfg.last_mode != MIDI_CUSTOM && cfg.last_mode != MIDI_DRUM && cfg.last_mode != MIDI_PIANO) cfg.last_mode = 0;
}

static void vel_cfg_load(void) {
    vel_store_t stored;
    eeconfig_read_user_datablock(&stored, 0, sizeof(stored));
    if (stored.cfg.magic == VEL_CFG_MAGIC) {
        cfg = stored.cfg;
        memcpy(key_min, stored.key_min, sizeof(key_min));
        memcpy(key_max, stored.key_max, sizeof(key_max));
        memcpy(key_flags, stored.key_flags, sizeof(key_flags));
    }
    vel_cfg_sane();
}

static void vel_cfg_save(void) {
    vel_store_t store;
    cfg.magic = VEL_CFG_MAGIC;
    store.cfg = cfg;
    memcpy(store.key_min, key_min, sizeof(key_min));
    memcpy(store.key_max, key_max, sizeof(key_max));
    memcpy(store.key_flags, key_flags, sizeof(key_flags));
    eeconfig_update_user_datablock(&store, 0, sizeof(store));
}

/* ---- Debug output -----------------------------------------------------------
 * F12 toggles. While on, MIDI channel 16 also carries:
 *   CC20 = measured speed / 10 (mm/s, so 80 means 800mm/s)  -- sent with each note on
 *   CC21 = strike time in 0.5ms steps                      -- sent with each note on
 *   CC22 = matrix scans per second / 50                    -- sent once a second
 * Use these to tune SPEED_SLOW / SPEED_FAST for your own playing.
 */
#define DEBUG_CHANNEL 15

enum pad_state {
    PAD_IDLE,     /* key up, waiting for the strike to start       */
    PAD_STRIKING, /* moving down past start, waiting for ON_TH     */
    PAD_ON,       /* note is sounding                              */
};

typedef struct {
    uint8_t  state;
    uint8_t  note;      /* note that is sounding (valid in PAD_ON) */
    int16_t  last;      /* travel at previous scan                 */
    int16_t  rest;      /* lowest travel since the last note off   */
    int16_t  start_th;  /* travel where the current strike began   */
    uint32_t start_us;  /* when it crossed start_th                */
    uint8_t  at_sent;   /* last aftertouch value sent              */
    uint32_t at_time;   /* when it was sent (ms)                   */
} pad_t;

static pad_t    pads[MATRIX_ROWS][MATRIX_COLS];
static uint8_t  pad_note[MATRIX_ROWS][MATRIX_COLS]; /* 0xFF = not a pad */
static uint32_t pad_note_refresh;
static uint32_t pad_preview_start;  /* !=0 while the layout is being shown */
static uint32_t last_scan_us;
static bool     debug_out;
static uint32_t debug_host_timer; /* !=0: the settings page turned it on; it must keep asking */
#define DEBUG_HOST_TIMEOUT 6000   /* ms without a renewal before it goes quiet again */
static uint16_t scan_count;
static uint32_t scan_count_timer;

/* Microseconds, from the 100kHz tickless system timer (10us resolution).
 * Only ever used as a difference, so wraparound is harmless. */
static inline uint32_t now_us(void) {
    return (uint32_t)chVTGetSystemTimeX() * (1000000 / CH_CFG_ST_FREQUENCY);
}

/* Time at which travel crossed `th`, interpolated between the previous scan
 * (travel a at time ta) and this one (travel b at time tb). */
static uint32_t crossing_us(int16_t a, int16_t b, int16_t th, uint32_t ta, uint32_t tb) {
    if (b == a) return tb;
    int32_t frac_q8 = ((int32_t)(th - a) << 8) / (b - a);
    if (frac_q8 < 0) frac_q8 = 0;
    if (frac_q8 > 256) frac_q8 = 256;
    return ta + (uint32_t)(((uint64_t)(tb - ta) * frac_q8) >> 8);
}

/* Squeeze the 1-127 the curve produced into the range this key is allowed to use. */
static uint8_t apply_range(uint8_t vel, uint8_t r, uint8_t c) {
    uint8_t lo = key_min[r][c] ? key_min[r][c] : cfg.vel_min;
    uint8_t hi = key_max[r][c] ? key_max[r][c] : cfg.vel_max;
    if (hi < lo) { uint8_t t = lo; lo = hi; hi = t; }
    if (lo == hi) return lo;
    return lo + (uint8_t)(((uint16_t)(vel - 1) * (hi - lo) + 63) / 126);
}

static uint8_t speed_to_velocity(float mm_per_s) {
    if (mm_per_s <= cfg.speed_slow) return 1;
    if (mm_per_s >= cfg.speed_fast) return 127;
    float x = (mm_per_s - cfg.speed_slow) / (float)(cfg.speed_fast - cfg.speed_slow);
    return 1 + (uint8_t)(pow(x, cfg.curve / 100.0f) * 126.0f + 0.5f);
}

static void refresh_pad_notes(void) {
    uint8_t layer = get_highest_layer(default_layer_state);
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            uint16_t kc    = keymap_key_to_keycode(layer, (keypos_t){.row = r, .col = c});
            pad_note[r][c] = (kc >= PAD_FIRST && kc <= PAD_LAST) ? (uint8_t)(kc - PAD_FIRST) : 0xFF;
        }
    }
}

/* One place that knows how a key speaks: a note, or a control change. */
static void pad_send_on(uint8_t r, uint8_t c, uint8_t num, uint8_t vel) {
    if (key_flags[r][c] & KEY_FLAG_CC)
        midi_send_cc(&midi_device, MIDI_PAD_CHANNEL, num, vel);
    else
        midi_send_noteon(&midi_device, MIDI_PAD_CHANNEL, num, vel);
}

static void pad_send_off(uint8_t r, uint8_t c, uint8_t num) {
    if (key_flags[r][c] & KEY_FLAG_CC)
        midi_send_cc(&midi_device, MIDI_PAD_CHANNEL, num, 0);
    else
        midi_send_noteoff(&midi_device, MIDI_PAD_CHANNEL, num, 0);
}

/* Pressing a key further than the trigger point sends this. Hall-effect keys keep
 * reporting depth after the note starts, so the keyboard can do what a pad with
 * aftertouch does. */
static void send_aftertouch(pad_t *p, uint8_t at) {
    switch (cfg.at_mode) {
        case 1: midi_send_aftertouch(&midi_device, MIDI_PAD_CHANNEL, p->note, at); break;
        case 2: midi_send_channelpressure(&midi_device, MIDI_PAD_CHANNEL, at); break;
        case 3: midi_send_cc(&midi_device, MIDI_PAD_CHANNEL, 1, at); break;
        default: return;
    }
    p->at_sent = at;
    p->at_time = timer_read32() | 1;
}

static void all_notes_off(void) {
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            pad_t *p = &pads[r][c];
            if (p->state == PAD_ON || key_held[r][c]) pad_send_off(r, c, p->note);
            key_held[r][c] = 0;
            p->state = PAD_IDLE;
            p->rest  = 0;
        }
    }
}

/* True only while midi_mode_toggle() is changing the mode. */
static bool mode_change_allowed;

/* Which typing layer to go back to. The Mac/Win switch on the back picks it. */
static uint8_t typing_layer = MAC_BASE;

/* Which of the three MIDI modes Fn+Esc comes back to. */
static uint8_t midi_layer = MIDI_MODE_DEFAULT;

static bool is_midi_layer(uint8_t l) {
    return l == MIDI_CUSTOM || l == MIDI_DRUM || l == MIDI_PIANO;
}

/* The default layer holds two layers at once in MIDI mode: the MIDI mode on
 * top, the typing layer under it. Keys the mode leaves transparent -- the ones
 * with no note on them -- then resolve on the typing layer and type normally,
 * and they follow the Mac/Win switch because that is the layer it picks. */
static layer_state_t midi_default(uint8_t mode) {
    return (1UL << typing_layer) | (1UL << mode);
}

/* The default layer is restored from EEPROM before we get here, so settings
 * left behind by another firmware -- the stock one, or a build with fewer
 * layers -- can point it at a layer this build does not have. The keyboard
 * then comes up on a layer where nothing types. Put it back on a real one. */
static void sanitize_default_layer(void) {
    uint8_t layer = get_highest_layer(default_layer_state);
    if (is_midi_layer(layer)) {
        midi_layer = layer; /* come back to the mode that was last in use */
        if (default_layer_state & (1UL << WIN_BASE)) typing_layer = WIN_BASE;
        if (default_layer_state == midi_default(midi_layer)) return;

        mode_change_allowed = true;
        default_layer_set(midi_default(midi_layer));
        mode_change_allowed = false;
        eeconfig_update_default_layer(default_layer_state);
        return;
    }
    if (layer == MAC_BASE || layer == WIN_BASE) return;

    mode_change_allowed = true;
    default_layer_set(1UL << typing_layer);
    mode_change_allowed = false;
    eeconfig_update_default_layer(default_layer_state);
}

void keyboard_post_init_user(void) {
    vel_cfg_load();
    /* In typing mode at power-up: come back to the MIDI mode last used. In MIDI
     * mode the layer state itself says which one, and sanitize takes it from there. */
    if (is_midi_layer(cfg.last_mode)) midi_layer = cfg.last_mode;
    sanitize_default_layer();
    refresh_pad_notes();
    last_scan_us     = now_us();
    scan_count_timer = timer_read32();
}

static bool midi_mode_active(void) {
    return is_midi_layer(get_highest_layer(default_layer_state));
}

layer_state_t default_layer_state_set_user(layer_state_t state) {
    if (!mode_change_allowed) {
        /* This came from the Mac/Win switch. Remember the choice, but stay in
         * MIDI mode if that is where we are -- only Fn+Esc changes modes. */
        uint8_t asked = get_highest_layer(state);
        if (asked == MAC_BASE || asked == WIN_BASE) {
            typing_layer = asked;
            if (midi_mode_active()) {
                /* Stay in the MIDI mode we are in. The switch is also read once at
                 * power-up, after the default layer has come back from EEPROM but
                 * before keyboard_post_init_user() -- midi_layer is still its
                 * compile-time default then, and using it threw the keyboard back
                 * to Drum on every replug. Take the mode from the layer state. */
                midi_layer = get_highest_layer(default_layer_state);
                return midi_default(midi_layer);
            }
        }
    }

    /* Mode changed: silence everything, rebuild the pad table */
    all_notes_off();
    pad_note_refresh = 0; /* forces refresh on next scan */
    return state;
}

/* Show the pad layout for a second. The colour says which mode it is. */
static void pad_preview_begin(void) {
#ifdef RGB_MATRIX_ENABLE
    refresh_pad_notes(); /* the preview draws from this table, so fill it now */
    pad_preview_start = timer_read32() | 1;
#endif
}

/* Fn+Esc. The mode is stored in QMK's default-layer byte in EEPROM, which the
 * firmware restores on boot, so the keyboard comes back in the same mode. */
static void midi_mode_toggle(void) {
    bool to_midi = !midi_mode_active();

    /* Leaving MIDI mode: the default-layer byte in EEPROM is about to say "typing"
     * and nothing else would remember which of the three modes was in use. Without
     * this, Fn+Esc after a power-off always came back in Drum. */
    if (!to_midi && cfg.last_mode != midi_layer) {
        cfg.last_mode = midi_layer;
        vel_cfg_save();
    }

    all_notes_off();
    mode_change_allowed = true;
    default_layer_set(to_midi ? midi_default(midi_layer) : (1UL << typing_layer));
    mode_change_allowed = false;

    /* Fn and Esc are still held down while this runs, and once the layer has
     * changed their release is looked up in the new layer -- where it is a pad,
     * which never types. The host would be left holding Esc for good, and a
     * stuck Esc breaks typing on every other keyboard attached to the machine
     * as well. Clear the key state, and drop any momentary layer Fn turned on,
     * since its release goes the same way. */
    clear_keyboard();
    layer_clear();

    eeconfig_update_default_layer(default_layer_state);

    /* Into MIDI mode: show the layout for a second, so you can see both that the
     * mode changed and which keys are pads. Back to typing: two white blinks. */
#ifdef RGB_MATRIX_ENABLE
    if (to_midi) {
        pad_preview_begin();
    } else {
        pad_preview_start = 0;
#    ifdef KEYCHRON_RGB_ENABLE
        backlight_indicator_start(150, 150, 2, (RGB){.r = 255, .g = 255, .b = 255});
#    endif
    }
#endif
}

/* Fn+1 / Fn+2 / Fn+3. Swap between the three MIDI modes without leaving MIDI
 * mode. Same clear_keyboard()/layer_clear() reasoning as above: Fn and the
 * number key are still held, and their release lands in the new layer. */
static void midi_mode_set(uint8_t layer) {
    if (!midi_mode_active()) return;
    if (get_highest_layer(default_layer_state) == layer) return;

    midi_layer = layer;

    all_notes_off();
    mode_change_allowed = true;
    default_layer_set(midi_default(layer));
    mode_change_allowed = false;

    clear_keyboard();
    layer_clear();

    eeconfig_update_default_layer(default_layer_state);
    pad_preview_begin();
}

/* Fn+Esc held together: flip the mode (once per press) */
static void check_mode_combo(void) {
    static uint32_t held_since = 0;
    static bool     fired      = false;

    bool both = analog_matrix_get_travel(MODE_KEY_A_ROW, MODE_KEY_A_COL) >= MODE_KEY_DEPTH &&
                analog_matrix_get_travel(MODE_KEY_B_ROW, MODE_KEY_B_COL) >= MODE_KEY_DEPTH;

    if (!both) {
        held_since = 0;
        fired      = false;
        return;
    }
    if (held_since == 0) held_since = timer_read32() | 1;
    if (!fired && timer_elapsed32(held_since) >= MODE_KEY_HOLD) {
        fired = true;
        midi_mode_toggle();
    }
}

/* Fn + 1/2/3 held together: pick the MIDI mode (once per press) */
/* Fn+4. Turn the typing pass-through on or off and remember it.
 * Two blinks say which way it went: white = the keys type, red = they do not.
 * Nothing here can lock the keyboard up: Fn+Esc and the back switch are read
 * off the physical keys, so getting back out never needs a keycode. */
static void passthru_toggle(void) {
    cfg.passthru = cfg.passthru ? 0 : 1;
    clear_keyboard(); /* Fn and the 4 are still down; do not let them stick */
    vel_cfg_save();
#if defined(RGB_MATRIX_ENABLE) && defined(KEYCHRON_RGB_ENABLE)
    backlight_indicator_start(150, 150, 2,
                              cfg.passthru ? (RGB){.r = 255, .g = 255, .b = 255}
                                           : (RGB){.r = 255, .g = 0, .b = 0});
#endif
}

static void check_bank_combo(void) {
    static const uint8_t bank_col[4]   = {BANK_KEY_1_COL, BANK_KEY_2_COL, BANK_KEY_3_COL, BANK_KEY_4_COL};
    static const uint8_t bank_layer[4] = {MIDI_DRUM, MIDI_PIANO, MIDI_CUSTOM, 0xFF};
    static uint32_t      held_since    = 0;
    static int8_t        held_idx      = -1;

    int8_t idx = -1;
    if (midi_mode_active() && analog_matrix_get_travel(MODE_KEY_A_ROW, MODE_KEY_A_COL) >= MODE_KEY_DEPTH) {
        for (uint8_t i = 0; i < 4; i++) {
            if (analog_matrix_get_travel(BANK_KEY_ROW, bank_col[i]) >= MODE_KEY_DEPTH) {
                idx = (int8_t)i;
                break;
            }
        }
    }

    if (idx < 0) { /* nothing held: ready for the next press */
        held_idx   = -1;
        held_since = 0;
        return;
    }
    if (idx != held_idx) { /* a different key went down: start timing it */
        held_idx   = idx;
        held_since = timer_read32() | 1;
        return;
    }
    if (held_since && timer_elapsed32(held_since) >= MODE_KEY_HOLD) {
        held_since = 0; /* fires once; stays 0 until the key comes back up */
        if (bank_layer[idx] == 0xFF) {
            passthru_toggle();
        } else {
            midi_mode_set(bank_layer[idx]);
        }
    }
}

#ifdef MODE_PROBE_ENABLE
/* Counts scans so the host can work out the real scan rate. */
volatile uint32_t mode_probe_scans = 0;
#endif

void matrix_scan_user(void) {
#ifdef MODE_PROBE_ENABLE
    mode_probe_scans++;
#endif
    uint32_t t_now  = now_us();
    uint32_t t_prev = last_scan_us;
    last_scan_us    = t_now;

    check_mode_combo();
    check_bank_combo();

    /* Launcher can rewrite the keymap at any time, so re-read it now and then */
    if (pad_note_refresh == 0 || timer_elapsed32(pad_note_refresh) > 500) {
        refresh_pad_notes();
        pad_note_refresh = timer_read32() | 1;
    }

    /* The settings page asks for the speed readout while its velocity tab is open
     * and renews the request every couple of seconds. Left on after the page was
     * closed, the keyboard went on sending CCs on channel 16 until it was unplugged
     * -- into whatever the DAW happened to be MIDI-learning. So it expires. */
    if (debug_out && debug_host_timer && timer_elapsed32(debug_host_timer) > DEBUG_HOST_TIMEOUT) {
        debug_out        = false;
        debug_host_timer = 0;
    }
    if (debug_out) {
        scan_count++;
        if (timer_elapsed32(scan_count_timer) >= 1000) {
            uint16_t per_50 = scan_count / 50;
            midi_send_cc(&midi_device, DEBUG_CHANNEL, 22, per_50 > 127 ? 127 : per_50);
            scan_count       = 0;
            scan_count_timer = timer_read32();
        }
    }

    /* Fn held: don't start new notes (Fn+key is for lighting etc.) */
    bool allow_new = !layer_state_is(MIDI_FN);

    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            uint8_t note = pad_note[r][c];
            pad_t  *p    = &pads[r][c];
            int16_t tr   = analog_matrix_get_travel(r, c);

            if (note == 0xFF) {
                if (p->state == PAD_ON) midi_send_noteoff(&midi_device, MIDI_PAD_CHANNEL, p->note, 0);
                p->state = PAD_IDLE;
                p->last  = tr;
                continue;
            }

            switch (p->state) {
                case PAD_IDLE:
                    if (tr < p->rest) p->rest = tr;
                    p->start_th = p->rest + TH(cfg.start_gap);
                    if (p->start_th > TH(cfg.on_th) - MM(0.2)) p->start_th = TH(cfg.on_th) - MM(0.2);
                    if (tr >= p->start_th && p->last < p->start_th) {
                        p->start_us = crossing_us(p->last, tr, p->start_th, t_prev, t_now);
                        p->state    = PAD_STRIKING;
                    }
                    /* fall through: a hard strike can cross both thresholds in one scan */
                    if (p->state != PAD_STRIKING) break;
                    // fall through
                case PAD_STRIKING:
                    if (tr < p->start_th) {
                        /* backed off before triggering */
                        p->state = PAD_IDLE;
                        p->rest  = tr;
                    } else if (tr >= TH(cfg.on_th) && allow_new) {
                        uint32_t on_us = crossing_us(p->last, tr, TH(cfg.on_th), t_prev, t_now);
                        uint32_t dt_us = on_us - p->start_us;
                        if (dt_us < 50) dt_us = 50;
                        float   dist_mm = (float)(TH(cfg.on_th) - p->start_th) / (10 * TRAVEL_SCALE);
                        float   speed   = dist_mm * 1e6f / (float)dt_us;
                        uint8_t vel     = apply_range(speed_to_velocity(speed), r, c);

                        if (debug_out) {
                            uint16_t s10 = (uint16_t)(speed / 10.0f);
                            uint32_t hm = dt_us / 500;
                            midi_send_cc(&midi_device, DEBUG_CHANNEL, 20, s10 > 127 ? 127 : s10);
                            midi_send_cc(&midi_device, DEBUG_CHANNEL, 21, hm > 127 ? 127 : hm);
                        }
                        if (key_flags[r][c] & KEY_FLAG_TOGGLE) {
                            /* each hit flips it: hold a loop on, hit again to stop */
                            if (key_held[r][c]) {
                                pad_send_off(r, c, note);
                                key_held[r][c] = 0;
                            } else {
                                pad_send_on(r, c, note, vel);
                                key_held[r][c] = 1;
                            }
                        } else {
                            pad_send_on(r, c, note, vel);
                        }
                        p->note     = note;
                        p->state    = PAD_ON;
                        p->at_sent  = 0;
                        p->at_time  = 0;
                    }
                    break;

                case PAD_ON:
                    if (tr <= TH(cfg.off_th)) {
                        if (p->at_sent) send_aftertouch(p, 0);
                        /* a toggle key keeps sounding until it is hit again */
                        if (!(key_flags[r][c] & KEY_FLAG_TOGGLE)) pad_send_off(r, c, p->note);
                        p->state = PAD_IDLE;
                        p->rest  = tr;
                    } else if (cfg.at_mode) {
                        /* how much further than the trigger point the key is pressed */
                        int16_t over = tr - TH(cfg.on_th);
                        int16_t span = TH(FULL_TRAVEL_UNIT) - TH(cfg.on_th);
                        if (over < 0) over = 0;
                        uint8_t at = span > 0 ? (uint8_t)((int32_t)over * 127 / span) : 0;
                        if (at > 127) at = 127;
                        if ((at > p->at_sent + 1 || at + 1 < p->at_sent) &&
                            (p->at_time == 0 || timer_elapsed32(p->at_time) >= 10)) {
                            send_aftertouch(p, at);
                        }
                    }
                    break;
            }
            p->last = tr;
        }
    }
}

/* ---- Settings over VIA raw HID ---------------------------------------------
 * The settings page talks to us through VIA's "custom value" commands, which
 * Keychron's own raw HID handler (0xA8-0xAB) leaves alone:
 *   07 40 <id> <value...>   set a value
 *   08 40 <id>              get a value (reply carries the value)
 *   09 40                   save the current values in the keyboard
 * 16-bit values are sent high byte first.
 */
#ifdef VIA_ENABLE
#    define VEL_CHANNEL 0x40

enum vel_value_id {
    VEL_ID_ON_TH = 1,  /* 0.1mm */
    VEL_ID_OFF_TH,     /* 0.1mm */
    VEL_ID_START_GAP,  /* 0.1mm */
    VEL_ID_SPEED_SLOW, /* mm/s, 2 bytes */
    VEL_ID_SPEED_FAST, /* mm/s, 2 bytes */
    VEL_ID_CURVE,      /* x100 */
    VEL_ID_DEBUG,      /* 0/1: send the measured speed as CCs on channel 16 */
    VEL_ID_AT_MODE,    /* 0 off / 1 poly aftertouch / 2 channel pressure / 3 CC1 */
    VEL_ID_VEL_MIN,    /* velocity range for keys without one of their own */
    VEL_ID_VEL_MAX,
    VEL_ID_KEY_RANGE,  /* per key: set [row][col][min][max], get [row][col] -> [min][max] */
    VEL_ID_KEY_FLAGS,  /* per key: set [row][col][flags], get [row][col] -> [flags] */
    VEL_ID_PASSTHRU,   /* 0/1: do keys with no note on them still type? */
    VEL_ID_MODE,       /* get -> [midi on?][MIDI layer]; set [layer] (0 = back to typing).
                        * Lets the settings page show, and follow, the mode the keyboard
                        * is really in, instead of editing one mode while another plays. */
    VEL_ID_VERSION,    /* get -> [MIDI_FW_VERSION]. Builds before v1.3 answer "unhandled". */
};

#ifdef MODE_PROBE_ENABLE
/* Diagnostics, compiled in only where a board asks for it. Lets the host read
 * the pad mode and the two mode-key depths, switch the mode, and fire a note
 * without a key press, so the USB MIDI path can be checked from the host
 * without anyone having to be at the keyboard. */
#    define MODE_PROBE_CHANNEL 0xBE
#endif

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    uint8_t *command_id = &data[0];
    uint8_t  channel_id = data[1];
    uint8_t  value_id   = data[2];
    uint8_t *value      = &data[3];

#ifdef MODE_PROBE_ENABLE
    if (channel_id == MODE_PROBE_CHANNEL) {
        switch (value_id) {
            case 1:
                if (!midi_mode_active()) midi_mode_toggle();
                break;
            case 2:
                if (midi_mode_active()) midi_mode_toggle();
                break;
            case 3:
                midi_send_noteon(&midi_device, MIDI_PAD_CHANNEL, value[0], value[1]);
                midi_send_noteoff(&midi_device, MIDI_PAD_CHANNEL, value[0], 0);
                break;
            case 4: { /* [row][col] -> travel, pad note, state. Answers "does this key reach the trigger?" */
                uint8_t qr = value[0], qc = value[1];
                if (qr < MATRIX_ROWS && qc < MATRIX_COLS) {
                    int16_t tr   = analog_matrix_get_travel(qr, qc);
                    value[2]     = (uint8_t)(tr >> 8);
                    value[3]     = (uint8_t)(tr & 0xFF);
                    value[4]     = pad_note[qr][qc];
                    value[5]     = pads[qr][qc].state;
                    uint16_t kc  = keymap_key_to_keycode(get_highest_layer(default_layer_state),
                                                         (keypos_t){.row = qr, .col = qc});
                    value[6]     = (uint8_t)(kc >> 8);
                    value[7]     = (uint8_t)(kc & 0xFF);
                } else {
                    value[2] = value[3] = value[4] = value[5] = value[6] = value[7] = 0xFF;
                }
                return; /* this reply carries its own bytes */
            }
            default:
                break; /* 0: report only */
        }
        value[0] = get_highest_layer(default_layer_state);
        value[1] = midi_mode_active() ? 1 : 0;
        value[2] = analog_matrix_get_travel(MODE_KEY_A_ROW, MODE_KEY_A_COL);
        value[3] = analog_matrix_get_travel(MODE_KEY_B_ROW, MODE_KEY_B_COL);
        value[4] = (uint8_t)MODE_KEY_DEPTH;
        value[5] = TRAVEL_SCALE;
        {
            uint32_t n = mode_probe_scans;
            value[6] = n & 0xFF;
            value[7] = (n >> 8) & 0xFF;
            value[8] = (n >> 16) & 0xFF;
            value[9] = (n >> 24) & 0xFF;
        }
        return;
    }
#endif

    if (channel_id != VEL_CHANNEL) {
        *command_id = id_unhandled;
        return;
    }

    switch (*command_id) {
        case id_custom_set_value:
            switch (value_id) {
                case VEL_ID_ON_TH: cfg.on_th = value[0]; break;
                case VEL_ID_OFF_TH: cfg.off_th = value[0]; break;
                case VEL_ID_START_GAP: cfg.start_gap = value[0]; break;
                case VEL_ID_SPEED_SLOW: cfg.speed_slow = (value[0] << 8) | value[1]; break;
                case VEL_ID_SPEED_FAST: cfg.speed_fast = (value[0] << 8) | value[1]; break;
                case VEL_ID_CURVE: cfg.curve = value[0]; break;
                case VEL_ID_DEBUG:
                    if (value[0] && !debug_out) {
                        scan_count       = 0;
                        scan_count_timer = timer_read32();
                    }
                    debug_out        = value[0] != 0;
                    debug_host_timer = debug_out ? (timer_read32() | 1) : 0;
                    return; /* not a stored setting */
                case VEL_ID_AT_MODE: cfg.at_mode = value[0]; break;
                case VEL_ID_VEL_MIN: cfg.vel_min = value[0]; break;
                case VEL_ID_VEL_MAX: cfg.vel_max = value[0]; break;
                case VEL_ID_PASSTHRU:
                    cfg.passthru = value[0] ? 1 : 0;
                    clear_keyboard(); /* do not leave a key held across the change */
                    break;
                case VEL_ID_MODE:
                    if (value[0] == 0) {
                        if (midi_mode_active()) midi_mode_toggle();
                    } else if (is_midi_layer(value[0])) {
                        if (midi_mode_active()) {
                            midi_mode_set(value[0]);
                        } else {
                            midi_layer = value[0];
                            midi_mode_toggle();
                        }
                    }
                    return; /* not a stored setting: nothing to sanity-check */
                case VEL_ID_KEY_RANGE:
                    if (value[0] < MATRIX_ROWS && value[1] < MATRIX_COLS) {
                        key_min[value[0]][value[1]] = value[2] > 127 ? 0 : value[2];
                        key_max[value[0]][value[1]] = value[3] > 127 ? 0 : value[3];
                    }
                    break;
                case VEL_ID_KEY_FLAGS:
                    if (value[0] < MATRIX_ROWS && value[1] < MATRIX_COLS) {
                        uint8_t *f = &key_flags[value[0]][value[1]];
                        /* changing how a key speaks: stop whatever it is doing first */
                        if (key_held[value[0]][value[1]]) {
                            pad_send_off(value[0], value[1], pads[value[0]][value[1]].note);
                            key_held[value[0]][value[1]] = 0;
                        }
                        *f = value[2] & (KEY_FLAG_CC | KEY_FLAG_TOGGLE);
                    }
                    break;
                default: *command_id = id_unhandled; return;
            }
            vel_cfg_sane();
            break;

        case id_custom_get_value:
            switch (value_id) {
                case VEL_ID_ON_TH: value[0] = cfg.on_th; break;
                case VEL_ID_OFF_TH: value[0] = cfg.off_th; break;
                case VEL_ID_START_GAP: value[0] = cfg.start_gap; break;
                case VEL_ID_SPEED_SLOW: value[0] = cfg.speed_slow >> 8; value[1] = cfg.speed_slow & 0xFF; break;
                case VEL_ID_SPEED_FAST: value[0] = cfg.speed_fast >> 8; value[1] = cfg.speed_fast & 0xFF; break;
                case VEL_ID_CURVE: value[0] = cfg.curve; break;
                case VEL_ID_DEBUG: value[0] = debug_out ? 1 : 0; break;
                case VEL_ID_AT_MODE: value[0] = cfg.at_mode; break;
                case VEL_ID_VEL_MIN: value[0] = cfg.vel_min; break;
                case VEL_ID_VEL_MAX: value[0] = cfg.vel_max; break;
                case VEL_ID_PASSTHRU: value[0] = cfg.passthru; break;
                case VEL_ID_VERSION: value[0] = MIDI_FW_VERSION; break;
                case VEL_ID_MODE:
                    value[0] = midi_mode_active() ? 1 : 0;
                    value[1] = midi_mode_active() ? get_highest_layer(default_layer_state) : midi_layer;
                    break;
                case VEL_ID_KEY_RANGE:
                    if (value[0] < MATRIX_ROWS && value[1] < MATRIX_COLS) {
                        value[2] = key_min[value[0]][value[1]];
                        value[3] = key_max[value[0]][value[1]];
                    } else {
                        value[2] = 0;
                        value[3] = 0;
                    }
                    break;
                case VEL_ID_KEY_FLAGS:
                    value[2] = (value[0] < MATRIX_ROWS && value[1] < MATRIX_COLS)
                                 ? key_flags[value[0]][value[1]] : 0;
                    break;
                default: *command_id = id_unhandled; return;
            }
            break;

        case id_custom_save:
            vel_cfg_save();
            break;

        default:
            *command_id = id_unhandled;
            break;
    }
}
#endif

/* ---- Reactive effects: let the colour drift -------------------------------
 * The "solid reactive" effects light the key you hit, but always in one fixed
 * colour. Slowly rewriting the base hue makes the colour keep moving, without
 * touching the effect itself -- so Keychron Launcher's effect list, speed and
 * brightness all keep working as they are.
 *
 * Always use the noeeprom version: writing the hue to EEPROM on every step
 * would wear it out.
 */
#ifdef RGB_MATRIX_ENABLE
/* One step every 30ms, 256 steps per lap -> about 7.7 seconds for a full circle.
 * Deliberately not on Launcher's speed slider: that one sets how quickly the
 * light fades after a hit, and sharing it would make the two impossible to
 * adjust separately. */
#    define HUE_STEP_MS 30

static bool hue_should_drift(void) {
    if (!rgb_matrix_is_enabled()) return false;
    switch (rgb_matrix_get_mode()) {
#    ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_SIMPLE
        case RGB_MATRIX_SOLID_REACTIVE_SIMPLE:
#    endif
#    ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTIWIDE
        case RGB_MATRIX_SOLID_REACTIVE_MULTIWIDE:
#    endif
#    ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTINEXUS
        case RGB_MATRIX_SOLID_REACTIVE_MULTINEXUS:
#    endif
            return true;
        default:
            return false;
    }
}

static void hue_drift_task(void) {
    static uint16_t last = 0;
    if (!hue_should_drift()) return;
    if (timer_elapsed(last) < HUE_STEP_MS) return;
    last = timer_read();
    rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue() + 1, rgb_matrix_get_sat(), rgb_matrix_get_val());
}

/* ---- Showing the layout on the way into MIDI mode -------------------------
 * For one second the board goes dark and only the pads light up. It runs in the
 * indicator hook, which paints over the frame the effect already rendered, so
 * Launcher's effect, speed and brightness are untouched -- and once the second
 * is up the board goes straight back to whatever it was doing.
 */
#    define PAD_PREVIEW_MS 1000

/* cyan = drum, green = piano, magenta = custom */
static void pad_preview_rgb(uint8_t *r, uint8_t *g, uint8_t *b) {
    switch (get_highest_layer(default_layer_state)) {
        case MIDI_DRUM:  *r = 0;   *g = 255; *b = 255; break;
        case MIDI_PIANO: *r = 0;   *g = 255; *b = 0;   break;
        default:         *r = 255; *g = 0;   *b = 255; break;
    }
}

bool rgb_matrix_indicators_user(void) {
    if (!pad_preview_start) return true;
    if (timer_elapsed32(pad_preview_start) >= PAD_PREVIEW_MS) {
        pad_preview_start = 0;
        return true;
    }

    uint8_t pr, pg, pb;
    pad_preview_rgb(&pr, &pg, &pb);

    rgb_matrix_set_color_all(0, 0, 0);
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            if (pad_note[r][c] == 0xFF) continue;
            uint8_t led = g_led_config.matrix_co[r][c];
            if (led != NO_LED) rgb_matrix_set_color(led, pr, pg, pb);
        }
    }
    return true;
}
#endif

/* ---- Which mode am I in? ---------------------------------------------------
 * The Caps Lock lamp is a plain single-colour LED on its own pin, nothing to do
 * with the RGB matrix, so using it costs no lighting setting anything.
 *
 * Solid means Caps Lock, as it always did. MIDI mode is a 60ms blip every two
 * seconds instead -- a pattern rather than a second brightness, so the two can
 * never be mistaken for each other, and all four combinations stay readable:
 *
 *     typing            dark
 *     typing + caps     solid
 *     MIDI              a blip every 2s
 *     MIDI + caps       solid, with a 60ms gap every 2s
 *
 * Short enough not to catch the eye while playing, long enough to find when
 * you look for it.
 */
/* Only on models with a discrete Caps Lock LED. The K2 HE has none, so it
 * does without the lamp; switching modes still blinks the backlight twice. */
#ifdef LED_CAPS_LOCK_PIN
#define LAMP_PERIOD_MS 2000
#define LAMP_BLIP_MS     60
#define LAMP_BOOT_SKIP 3500 /* Keychron's own power-on indicator holds this LED first */

static void mode_lamp_task(void) {
    static bool written, last;

    if (timer_read32() < LAMP_BOOT_SKIP) return;

    bool caps = host_keyboard_led_state().caps_lock;
    bool want = caps;
    if (midi_mode_active()) {
        bool blip = (timer_read32() % LAMP_PERIOD_MS) < LAMP_BLIP_MS;
        want      = caps ? !blip : blip;
    }

    if (!written || want != last) {
        gpio_write_pin(LED_CAPS_LOCK_PIN, want ? LED_PIN_ON_STATE : !LED_PIN_ON_STATE);
        last    = want;
        written = true;
    }
}

/* We drive that LED ourselves, so QMK must not also write it on lock changes. */
bool led_update_user(led_t led_state) {
    return false;
}
#endif

void housekeeping_task_user(void) {
#ifdef RGB_MATRIX_ENABLE
    hue_drift_task();
#endif
#ifdef LED_CAPS_LOCK_PIN
    mode_lamp_task();
#endif
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (keycode >= PAD_FIRST && keycode <= PAD_LAST) {
        return false; /* pads are driven from matrix_scan_user, never type */
    }
    switch (keycode) {
        case MIDI_PANIC:
            if (record->event.pressed) {
                all_notes_off();
                for (uint8_t ch = 0; ch < 16; ch++) midi_send_cc(&midi_device, ch, 123, 0);
            }
            return false;
        case MIDI_DEBUG:
            if (record->event.pressed) {
                debug_out        = !debug_out;
                debug_host_timer = 0; /* turned on by hand: stays on until turned off */
                scan_count       = 0;
                scan_count_timer = timer_read32();
            }
            return false;
    }
    /* Pass-through off: in MIDI mode nothing but the pads speaks. Fn is the one
     * exception, so Fn+F11 (panic) and Fn+F12 (debug) stay reachable.
     *
     * A key is silenced as a pair: its press here, and then its own release. A
     * release whose press was NOT silenced must go through -- the key went down
     * before MIDI mode began. Fn does exactly that on every Fn+Esc: it goes down
     * as the typing layer's MO(1), and Keychron's factory-reset watcher counts
     * that press. Dropping the release (v1.3 did) left the watcher believing Fn
     * was still held, and from then on it swallowed J and Z in typing mode and
     * would have run a factory reset on J+Z held for three seconds. */
    static matrix_row_t silenced[MATRIX_ROWS];
    uint8_t             row = record->event.key.row, col = record->event.key.col;
    if (row < MATRIX_ROWS && col < MATRIX_COLS) {
        if (record->event.pressed) {
            if (midi_mode_active() && !cfg.passthru && keycode != FN_MIDI) {
                silenced[row] |= ((matrix_row_t)1 << col);
                return false;
            }
            silenced[row] &= ~((matrix_row_t)1 << col);
        } else if (silenced[row] & ((matrix_row_t)1 << col)) {
            silenced[row] &= ~((matrix_row_t)1 << col);
            return false;
        }
    }
    return true;
}
