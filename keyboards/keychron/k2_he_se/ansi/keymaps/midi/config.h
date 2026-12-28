#pragma once
#define MIDI_ADVANCED

/* 設定＋キーごとのベロシティ範囲と動作 (vel_store_t) */
#define EECONFIG_USER_DATA_SIZE 320

/* Mac, Mac Fn, Win, Win Fn, MIDI custom, MIDI Fn, MIDI drum, MIDI piano */
#define DYNAMIC_KEYMAP_LAYER_COUNT 8

/* The K2 HE's bottom row is one key shorter than the K8 HE's, so Fn lands on
 * column 10 instead of 11. Esc is at [0,0] on both. */
#define MODE_KEY_A_COL 10

/* Enables the raw HID mode/MIDI self-test channel while this revision is being
 * brought up. The K8 HE firmware does not define it. */
#define MODE_PROBE_ENABLE

/* Measured on this keyboard with the firmware's own debug output: a comfortable
 * hard strike lands at 740-930 mm/s and ordinary playing around 150-400, with
 * the softest taps near 50. The shared defaults (80 and 1100) were set for the
 * K8 HE, whose sensors swing about half as far over the same travel, so full
 * velocity was effectively out of reach here and soft taps all collapsed to 1. */
#define DEF_SPEED_SLOW   45
#define DEF_SPEED_FAST  800
