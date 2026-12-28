VIA_ENABLE = yes
MIDI_ENABLE = yes

# The STM32F401 has only 3 user USB endpoints and stock firmware uses all of
# them (shared keyboard / raw HID / XInput). Drop the game controller
# interfaces to make room for USB MIDI.
JOYSTICK_ENABLE = no
OPT_DEFS := $(filter-out -DXINPUT_ENABLE,$(OPT_DEFS))
