// SPDX-License-Identifier: MIT
// Hardware-independent part of T-Encoder LED Web: LED ring effects, the rotary
// encoder decoder, the knob state machine and the JSON state API. The host
// simulation compiles this file unchanged.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The T-Encoder lights its knob ring with two WS2812 LEDs on one data line.
#define LED_RING_COUNT 2

typedef enum {
    LED_EFFECT_RAINBOW,
    LED_EFFECT_BREATHE,
    LED_EFFECT_SOLID,
    LED_EFFECT_BLINK,
    LED_EFFECT_CANDLE,
    LED_EFFECT_OFF,
    LED_EFFECT_COUNT,
} led_effect_t;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} led_rgb_t;

// What the user chooses. Brightness is a percentage.
typedef struct {
    led_effect_t effect;
    led_rgb_t color; // Used by the breathe, solid and blink effects
    uint8_t brightness;
    bool sound;      // Buzzer clicks for knob presses
} led_settings_t;

#define LED_DEFAULT_BRIGHTNESS 30
#define LED_SETTINGS_DEFAULT()                                                                          \
    ((led_settings_t){                                                                                  \
        .effect = LED_EFFECT_RAINBOW, .color = {0xff, 0x40, 0x00}, .brightness = LED_DEFAULT_BRIGHTNESS, \
        .sound = true})

// "rainbow", "breathe", ...: the names used by the web API and the led command.
const char *led_effect_id(led_effect_t effect);
// "Rainbow", "Breathe", ...: the names shown in the web page.
const char *led_effect_label(led_effect_t effect);
bool led_effect_parse(const char *id, led_effect_t *out);
bool led_effect_uses_color(led_effect_t effect);

// A long press steps through these colors.
#define LED_PALETTE_SIZE 8
#define LED_STATUS_JSON_MAX 768
extern const led_rgb_t led_palette[LED_PALETTE_SIZE];
// The palette color after the first palette entry equal to current, or the first entry.
led_rgb_t led_palette_next(led_rgb_t current);

void led_color_to_hex(led_rgb_t color, char out[8]);
// Accepts "#rrggbb" or "rrggbb".
bool led_color_parse(const char *text, led_rgb_t *out);
// Turns the hue by units of 1/1530 of the circle (255 per 60 degrees) and keeps the
// largest and smallest channel, so saturation and value stay exact. A gray turns into
// the fully saturated hue reached from red, so turning the knob always shows a color.
led_rgb_t led_color_rotate_hue(led_rgb_t color, int units);

// The 8-bit color of ring LED index (0..LED_RING_COUNT-1) at now_ms, before brightness.
led_rgb_t led_effect_color(const led_settings_t *settings, unsigned index, uint64_t now_ms);

// WS2812 scale for a brightness percentage: 0 is off, 100 is 255, squared in between
// so that each step looks similar to the eye; any non-zero brightness is at least 1.
uint8_t led_ws2812_level(uint8_t brightness);
led_rgb_t led_apply_level(led_rgb_t color, uint8_t level);

// ---- rotary encoder --------------------------------------------------------------
// Quadrature decoder for the knob's A (GPIO36) and B (GPIO37) contacts, sampled every
// millisecond. A level must be read twice in a row before it counts, which removes
// single-sample glitches. One detent is two transitions (ROTARY_ENCODER_STEPS 2 in
// LILYGO's example) and is reported when the contacts come to rest (both high or
// both low), so contact bounce and a missed transition never shift the detents.
typedef struct {
    uint8_t state;     // Accepted A:B levels, A in bit 1
    uint8_t candidate; // Last raw sample
    int8_t steps;      // Transitions since the last rest position, + is clockwise
} led_encoder_t;

void led_encoder_init(led_encoder_t *encoder, bool a, bool b);
// Returns +1 for a clockwise detent, -1 for a counter-clockwise one, otherwise 0.
int led_encoder_update(led_encoder_t *encoder, bool a, bool b);

// ---- knob button -----------------------------------------------------------------
// Debounced; a short press is a click, holding it is a long press.
typedef enum {
    LED_BTN_NONE,
    LED_BTN_CLICK,
    LED_BTN_LONG_PRESS,
} led_btn_event_t;

#define LED_BTN_DEBOUNCE_MS 30
#define LED_BTN_LONG_PRESS_MS 700

typedef struct {
    bool raw;            // Last sampled level, true while pressed
    bool pressed;        // Debounced level
    bool long_reported;  // The current press already fired, or must not fire, an event
    uint64_t raw_since;  // When raw last changed
    uint64_t press_at;   // When the debounced press started
} led_button_t;

void led_button_init(led_button_t *button, bool pressed, uint64_t now_ms);
led_btn_event_t led_button_update(led_button_t *button, bool pressed, uint64_t now_ms);

// ---- knob: button plus encoder ---------------------------------------------------
// Turning the knob changes the brightness. Turning it while it is pressed down
// changes the hue instead, and that press then counts as neither a click nor a
// long press.
#define LED_BRIGHTNESS_STEP 5
#define LED_HUE_STEP_UNITS 51 // 12 degrees: 30 detents turn the hue once around

typedef struct {
    led_button_t button;
} led_knob_t;

typedef struct {
    led_btn_event_t button; // LED_BTN_CLICK or LED_BTN_LONG_PRESS, else LED_BTN_NONE
    int brightness_detents; // Turned while released, + is clockwise
    int hue_detents;        // Turned while pressed, + is clockwise
} led_knob_actions_t;

void led_knob_init(led_knob_t *knob, bool pressed, uint64_t now_ms);
led_knob_actions_t led_knob_update(led_knob_t *knob, bool pressed, int detents, uint64_t now_ms);

// ---- settings --------------------------------------------------------------------
// What a click, a long press and turning the knob do.
void led_settings_next_effect(led_settings_t *settings);
void led_settings_next_color(led_settings_t *settings);
void led_settings_turn_brightness(led_settings_t *settings, int detents);
void led_settings_turn_hue(led_settings_t *settings, int detents);
// Applies one led_knob_update() result. Returns true if it changed the settings.
bool led_settings_apply_knob(led_settings_t *settings, const led_knob_actions_t *actions);

// Applies a JSON object such as {"effect":"solid","color":"#00ff88","brightness":50,"sound":false}
// or {"next":"effect"} / {"next":"color"}. Fields that are absent keep their value. On
// error the settings are unchanged and err holds a message.
bool led_settings_apply_json(led_settings_t *settings, const char *json, char *err, size_t err_len);

typedef struct {
    const char *board;   // "T-Encoder"
    const char *ip;      // "" while offline
    bool hub_connected;
} led_status_info_t;

// {"board":...,"leds":2,"effect":...,"effects":[...],"palette":[...],"color":"#rrggbb",
//  "brightness":30,"sound":true,"ip":...,"hub":true}. Returns the length like snprintf.
int led_status_json(const led_settings_t *settings, const led_status_info_t *info, char *buf, size_t len);

#ifdef __cplusplus
}
#endif
