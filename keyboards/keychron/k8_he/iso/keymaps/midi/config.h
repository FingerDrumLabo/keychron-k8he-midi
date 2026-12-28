#pragma once
#define MIDI_ADVANCED

/* 設定＋キーごとのベロシティ範囲と動作 (vel_store_t) */
#define EECONFIG_USER_DATA_SIZE 320

/* Mac / Win / MIDI, each with its own Fn layer */
#define DYNAMIC_KEYMAP_LAYER_COUNT 8

/* Host-side diagnostics: read the mode and any key's travel over raw HID. */
#define MODE_PROBE_ENABLE
