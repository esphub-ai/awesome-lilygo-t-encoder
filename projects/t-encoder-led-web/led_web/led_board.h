// SPDX-License-Identifier: MIT
// LILYGO T-Encoder hardware. Pins from LILYGO's pin map and examples
// (Xinyuan-LilyGO/T-Encoder, see NOTICE.md):
//   rotary encoder A / B   GPIO36 / GPIO37  input-only, 10 kΩ external pull-ups
//   encoder push (C)       GPIO38           low while pressed, 10 kΩ external pull-up
//   WS2812 LED ring data   GPIO25           two LEDs, GRB order
//   passive buzzer         GPIO19           through an S8050 transistor
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "led_logic.h"

#define BOARD_NAME "T-Encoder"

#define BOARD_ENCODER_A_GPIO 36
#define BOARD_ENCODER_B_GPIO 37
#define BOARD_KNOB_GPIO 38
#define BOARD_LED_GPIO 25
#define BOARD_BUZZER_GPIO 19

// Configures the pins, turns the LEDs off and starts sampling the encoder.
esp_err_t led_board_init(void);
// Writes one color per ring LED, already scaled for brightness.
void led_board_ring_write(const led_rgb_t colors[LED_RING_COUNT]);
bool led_board_knob_pressed(void);
// Detents turned since the last call, + is clockwise.
int led_board_take_detents(void);
// Starts a tone that stops by itself after duration_ms. Does not block.
void led_board_beep(uint32_t frequency_hz, uint32_t duration_ms);
