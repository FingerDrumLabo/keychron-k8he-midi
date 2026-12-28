JOYSTICK_ENABLE = yes
JOYSTICK_DRIVER = digital
KEYCHRON_RGB_ENABLE = yes
# Inscrease stack size to avoid crushing of eeprom_update_block()
USE_PROCESS_STACKSIZE = 0x2000
USE_FPU = yes

OPT_DEFS += -DSHARED_EP_ENABLE -DKEYBOARD_SHARED_EP
OPT_DEFS += -DXINPUT_ENABLE

include keyboards/keychron/common/analog_matrix/analog_matrix.mk
include keyboards/keychron/common/keychron_common.mk
# Wireless (keyboard over Bluetooth / 2.4 GHz; MIDI stays USB-only). The
# published k2_he definition's wireless pins (C4 reset, A4 interrupt, B0 USB
# sense) are analog inputs on this revision (PID 0x0E24); the pins this revision
# really uses are in config.h, read out of the factory firmware and confirmed on
# the keyboard over Bluetooth on 2026-12-26. Build with K2SE_WIRELESS=no to
# leave wireless out.
ifneq ($(strip $(K2SE_WIRELESS)), no)
include keyboards/keychron/common/wireless/wireless.mk
endif
# This folder's keyboard file is k2_he.c, but QMK only auto-builds <folder>.c
# (k2_he_se.c). Without this line it is never compiled: keyboard_post_init_kb()
# stays the weak default, so keychron_common_init(), the Mac/Win switch
# (dip_switch_update_kb) and the wireless start-up never run.
SRC += k2_he.c

VPATH += $(TOP_DIR)/keyboards/keychron

OPT = 2
