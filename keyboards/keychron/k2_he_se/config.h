/* Copyright 2024 ~ 2025 @ Keychron (https://www.keychron.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "eeconfig_kb.h"

/* External EEPROM Configuration*/
#define I2C_DRIVER I2CD3
#define I2C1_SCL_PIN A8
#define I2C1_SDA_PIN C9
/* The factory firmware drives C8 as the EEPROM write-protect line and uses B10
 * as the wireless module's chip select. Without wireless B10 is free and C8 is
 * held low by the board defaults, which is why writes have always worked. */
#ifdef LK_WIRELESS_ENABLE
#    define EXTERNAL_EEPROM_WP_PIN C8
#else
#    define EXTERNAL_EEPROM_WP_PIN B10
#endif

/* Analog Matrix Configuration -- K2 HE Special Edition (PID 0x0E24)
 *
 * Read out of the factory firmware by disassembly rather than taken from the
 * published k2_he definition, which describes a different revision. The same
 * reading applied to the K8 HE factory image reproduces its published
 * definition exactly, pin for pin, which is what makes these values
 * trustworthy.
 *
 * Twelve analog inputs, converted in one twelve-channel sequence:
 *   index 0-5   rows 0-5 of columns 0-7
 *   index 6-11  rows 0-5 of columns 8-15
 * A15/C10/C11 carry (col % 8) as a three-bit address. The shift register is
 * loaded once per scan with 0x8080, least significant bit first over sixteen
 * bits, which lands a one on outputs 0 and 8 -- one enable for each half of
 * the columns. None of these three address pins appear in the published
 * definition at all.
 *
 * Sensor power is D2, not C13, and the wake-up pin is C15, not C5 -- C5 is one
 * of the twelve analog inputs here.
 */
#define ANALOG_MATRIX_POWER_PIN D2
#define ANALOG_MATRIX_POWER_ENABLE_LEVEL 1
#define ANALOG_MATRIX_WAKEUP_PIN C15
#define ANALOG_MATRIX_POWER_SETTLE_MS 500

#define ANALOG_ADC_CHANNELS 12
#define ANALOG_ROW_PIN_COUNT 12
#define ANALOG_ROW_PINS \
    { C0, C2, A0, A2, A4, C5, C1, C3, A1, A3, C4, B0 }

#define ANALOG_COL_ADDR_PINS \
    { A15, C10, C11 }
#define ANALOG_COL_ADDR_BITS 3
#define ANALOG_SHIFT_BITS 16

/* Measured on the keyboard, every combination of the sixteen shift-register
 * bits against all eight addresses: data bit b lands on output 15-b, output n
 * is column n, and that output only reaches the ADC while the address reads
 * n % 8. Outputs 0-7 come back on the first six inputs and outputs 8-15 on the
 * next six, so one conversion carries column n and column n+8 together --
 * eight steps for sixteen columns, which is also why there are twelve inputs.
 * Reading all ninety-six keys this way gives a sane value for every one. */
#define ANALOG_COLS_PER_STEP 2
#define ANALOG_COL_PATTERN(step) ((uint16_t)(0x8080u >> (step)))

/* The sensors on this revision idle around 3450 rather than the 3000 the shared
 * defaults assume, and the shared validity window stops at 3500. Half of the
 * resting readings therefore landed outside it and were thrown away before
 * calibration ever saw them, which read as a dead key. */
#define DEFAULT_ZERO_TRAVEL_VALUE 3450

/* Measured from the keys auto-calibration had actually seen bottomed out:
 * 1516 to 1952 counts, averaging about 1700, against the 900 the shared
 * default assumes. Leaving it at 900 made every depth read nearly twice what
 * it was, which is what capped velocity. Keychron's own confidence scoring
 * treats anything over 1100 as a good range, so 900 is the K8 HE's figure
 * rather than a universal one. */
#define DEFAULT_FULL_RANGE 1700
#define VALID_ANALOG_RAW_VALUE_MAX 4000
/* Tuned down from the 200us used while the wiring was unknown. This board
 * reloads the shift register on every step, so both of these are paid eight
 * times per scan and the scan rate is what velocity measurement lives on. */
#define ANALOG_COL_SETTLE_US 40
#define ANALOG_SHIFT_DELAY 8

/* The shift register, confirmed from the factory firmware: data on B8, clock
 * on B7, clear on B9, idling released. The published definition hands exactly
 * these three pins to the backlight driver instead, so the key scan and the
 * backlight were resetting each other's state. */
#define HC164_DS B8
#define HC164_CP B7
#define HC164_MR B9
#define ANALOG_MR_IDLE_HIGH 1

/* Joystick Configuration */
#ifdef JOYSTICK_ENABLE
#    define JOYSTICK_AXIS_COUNT 6
#    define JOYSTICK_BUTTON_COUNT 16
#endif

/* SPI Configuration */
#if defined(RGB_MATRIX_ENABLE) || defined(LK_WIRELESS_ENABLE)
#    define SPI_DRIVER SPID1
#    define SPI_SCK_PIN A5
#    define SPI_MISO_PIN A6
#    define SPI_MOSI_PIN A7
#endif

/* SNLED27351 Driver Configuration */
#if defined(RGB_MATRIX_ENABLE)
/* This revision swaps the two groups of pins around compared with the published
 * definition: the shift register took over B7/B8/B9, and the backlight driver
 * moved to B3/B4 with its shutdown line on B5. Read out of the factory
 * firmware -- the same reading applied to the K8 HE image returns B8/B9, which
 * is exactly what the K8 HE's published definition says, so the method holds. */
#    define SNLED27351_SELECT_PINS \
        { B3, B4 }
#    define SNLED27351_SDB_PIN B5
#    define SNLED27351_PHASE_CHANNEL SNLED27351_SCAN_PHASE_9_CHANNEL
#    define SNLED27351_SPI_DIVISOR 16
#endif

/* Wireless Configuration */
#ifdef LK_WIRELESS_ENABLE
/* Hardware Configuration */
#    define SPI_SCK_PIN A5
#    define SPI_MISO_PIN A6
#    define SPI_MOSI_PIN A7

#    define P24G_MODE_SELECT_PIN A9
#    define BT_MODE_SELECT_PIN A10

/* Read out of the factory firmware (v1.0.3, PID 0x0E24). The same reading of
 * the K8 HE factory image gives C4 / B1 / A4 / B0 / B13 / A15, its published
 * values, so the method holds. On this revision:
 *   module reset            B6   (published: C4, an analog input here)
 *   module -> MCU interrupt B1   (same)
 *   MCU -> module / SPI CS  B10  (published: A4, an analog input here)
 *   USB power sense         C7   (published: B0, an analog input here)
 *   charging                B13  (same)
 *   low-battery LED         B12, lit high */
#    define LKBT51_RESET_PIN B6
#    define WIRELESS_TO_MCU_INT_PIN B1
#    define MCU_TO_WIRELESS_INT_PIN B10

#    define USB_POWER_SENSE_PIN C7
#    define USB_POWER_CONNECTED_LEVEL 0

#    define BAT_CHARGING_PIN B13
#    define BAT_CHARGING_LEVEL 0

#    define BAT_LOW_LED_PIN B12
#    define BAT_LOW_LED_PIN_ON_STATE 1

#    if defined(RGB_MATRIX_ENABLE)
#        define BT_INDCATION_LED_MATRIX_LIST \
            { 17, 18, 19 }
#        define P24G_INDICATION_LED_INDEX 20

#        define BAT_LEVEL_LED_LIST \
            { 17, 18, 19, 20, 21, 22, 23, 24, 25, 26 }

/* Reinit LED driver on tranport changed */
#        define LED_DRIVER_REINIT_ON_TRANSPORT_CHANGE
#    endif

/* Keep USB connection in wireless mode */
#    define KEEP_USB_CONNECTION_IN_WIRELESS_MODE

/* Enable wireless NKRO */
#    define WIRELESS_NKRO_ENABLE
#endif

/* Factory Test Keys */
#define FN_KEY_1 MO(1)
#define FN_KEY_2 MO(3)
#define FN_BL_TRIG_KEY KC_END
