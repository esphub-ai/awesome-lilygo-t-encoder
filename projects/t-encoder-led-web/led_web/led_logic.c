// SPDX-License-Identifier: MIT
#include "led_logic.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"

#define PI 3.14159265358979323846
#define RAINBOW_PERIOD_MS 4000
#define BREATHE_PERIOD_MS 3000
#define BLINK_PERIOD_MS 1000
#define CANDLE_STEP_MS 90

static const struct {
    const char *id;
    const char *label;
    bool uses_color;
} k_effects[LED_EFFECT_COUNT] = {
    [LED_EFFECT_RAINBOW] = {"rainbow", "Rainbow", false},
    [LED_EFFECT_BREATHE] = {"breathe", "Breathe", true},
    [LED_EFFECT_SOLID] = {"solid", "Solid", true},
    [LED_EFFECT_BLINK] = {"blink", "Blink", true},
    [LED_EFFECT_CANDLE] = {"candle", "Candle", false},
    [LED_EFFECT_OFF] = {"off", "Off", false},
};

const led_rgb_t led_palette[LED_PALETTE_SIZE] = {
    {0xff, 0x40, 0x00}, // Orange
    {0xff, 0x00, 0x00}, // Red
    {0xff, 0xc0, 0x00}, // Yellow
    {0x00, 0xff, 0x40}, // Green
    {0x00, 0xd0, 0xff}, // Cyan
    {0x00, 0x30, 0xff}, // Blue
    {0xa0, 0x00, 0xff}, // Purple
    {0xff, 0xff, 0xff}, // White
};

const char *led_effect_id(led_effect_t effect)
{
    return effect < LED_EFFECT_COUNT ? k_effects[effect].id : "off";
}

const char *led_effect_label(led_effect_t effect)
{
    return effect < LED_EFFECT_COUNT ? k_effects[effect].label : "Off";
}

bool led_effect_parse(const char *id, led_effect_t *out)
{
    for (int i = 0; id && i < LED_EFFECT_COUNT; ++i) {
        if (strcmp(id, k_effects[i].id) == 0) {
            *out = (led_effect_t)i;
            return true;
        }
    }
    return false;
}

bool led_effect_uses_color(led_effect_t effect)
{
    return effect < LED_EFFECT_COUNT && k_effects[effect].uses_color;
}

static bool same_color(led_rgb_t a, led_rgb_t b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

led_rgb_t led_palette_next(led_rgb_t current)
{
    for (int i = 0; i < LED_PALETTE_SIZE; ++i) {
        if (same_color(led_palette[i], current)) {
            return led_palette[(i + 1) % LED_PALETTE_SIZE];
        }
    }
    return led_palette[0];
}

void led_color_to_hex(led_rgb_t color, char out[8])
{
    snprintf(out, 8, "#%02x%02x%02x", color.r, color.g, color.b);
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool led_color_parse(const char *text, led_rgb_t *out)
{
    if (!text) return false;
    if (text[0] == '#') text++;
    if (strlen(text) != 6) return false;
    uint8_t v[3];
    for (int i = 0; i < 3; ++i) {
        int hi = hex_digit(text[2 * i]);
        int lo = hex_digit(text[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        v[i] = (uint8_t)(hi * 16 + lo);
    }
    *out = (led_rgb_t){v[0], v[1], v[2]};
    return true;
}

static uint8_t to_byte(double v)
{
    if (v <= 0) return 0;
    if (v >= 255) return 255;
    return (uint8_t)(v + 0.5);
}

static led_rgb_t scale(led_rgb_t c, double k)
{
    return (led_rgb_t){to_byte(c.r * k), to_byte(c.g * k), to_byte(c.b * k)};
}

// hue in [0, 1); saturation and value in [0, 1].
static led_rgb_t hsv_to_rgb(double hue, double sat, double val)
{
    double h = (hue - floor(hue)) * 6.0;
    int sector = (int)h % 6;
    double f = h - floor(h);
    double p = val * (1 - sat);
    double q = val * (1 - sat * f);
    double t = val * (1 - sat * (1 - f));
    double r, g, b;
    switch (sector) {
    case 0: r = val, g = t, b = p; break;
    case 1: r = q, g = val, b = p; break;
    case 2: r = p, g = val, b = t; break;
    case 3: r = p, g = q, b = val; break;
    case 4: r = t, g = p, b = val; break;
    default: r = val, g = p, b = q; break;
    }
    return (led_rgb_t){to_byte(r * 255), to_byte(g * 255), to_byte(b * 255)};
}

// Hue in integer units: 255 per 60 degree sector, LED_HUE_UNITS per circle. A color keeps
// its largest and smallest channel, so saturation and value never drift, and fully
// saturated colors such as the palette turn without any rounding.
#define LED_HUE_UNITS (6 * 255)

static int div_round(int num, int den)
{
    return num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den);
}

led_rgb_t led_color_rotate_hue(led_rgb_t color, int units)
{
    int r = color.r, g = color.g, b = color.b;
    int max = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int min = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int delta = max - min;
    int hue;
    if (delta == 0) {
        // Gray, white or black: start from fully saturated red at the same value.
        if (max == 0) max = 255;
        min = 0;
        delta = max;
        hue = 0;
    } else if (max == r) {
        hue = div_round(255 * (g - b), delta);
    } else if (max == g) {
        hue = 2 * 255 + div_round(255 * (b - r), delta);
    } else {
        hue = 4 * 255 + div_round(255 * (r - g), delta);
    }
    hue = ((hue + units) % LED_HUE_UNITS + LED_HUE_UNITS) % LED_HUE_UNITS;
    int f = hue % 255;
    int up = min + div_round(delta * f, 255);
    int down = max - div_round(delta * f, 255);
    switch (hue / 255) {
    case 0: return (led_rgb_t){(uint8_t)max, (uint8_t)up, (uint8_t)min};
    case 1: return (led_rgb_t){(uint8_t)down, (uint8_t)max, (uint8_t)min};
    case 2: return (led_rgb_t){(uint8_t)min, (uint8_t)max, (uint8_t)up};
    case 3: return (led_rgb_t){(uint8_t)min, (uint8_t)down, (uint8_t)max};
    case 4: return (led_rgb_t){(uint8_t)up, (uint8_t)min, (uint8_t)max};
    default: return (led_rgb_t){(uint8_t)max, (uint8_t)min, (uint8_t)down};
    }
}

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

led_rgb_t led_effect_color(const led_settings_t *settings, unsigned index, uint64_t now_ms)
{
    switch (settings->effect) {
    case LED_EFFECT_RAINBOW: {
        // The ring's LEDs sit opposite each other and show opposite hues.
        double hue = (double)(now_ms % RAINBOW_PERIOD_MS) / RAINBOW_PERIOD_MS + (double)index / LED_RING_COUNT;
        return hsv_to_rgb(hue, 1, 1);
    }
    case LED_EFFECT_BREATHE: {
        double phase = (double)(now_ms % BREATHE_PERIOD_MS) / BREATHE_PERIOD_MS;
        double level = (1 - cos(2 * PI * phase)) / 2;          // 0 at the start of a breath
        return scale(settings->color, 0.03 + 0.97 * level * level); // Squared: looks even to the eye
    }
    case LED_EFFECT_SOLID:
        return settings->color;
    case LED_EFFECT_BLINK:
        return (now_ms % BLINK_PERIOD_MS) < BLINK_PERIOD_MS / 2 ? settings->color : (led_rgb_t){0, 0, 0};
    case LED_EFFECT_CANDLE: {
        // Smoothly interpolated random flicker of a warm flame, independent per LED.
        uint32_t step = (uint32_t)(now_ms / CANDLE_STEP_MS);
        uint32_t seed = index * 0x9e3779b9U;
        double f = (double)(now_ms % CANDLE_STEP_MS) / CANDLE_STEP_MS;
        double a = (hash32(step ^ seed) & 0xff) / 255.0;
        double b = (hash32((step + 1) ^ seed) & 0xff) / 255.0;
        double level = a + (b - a) * f;
        return scale((led_rgb_t){255, 110, 12}, 0.45 + 0.55 * level);
    }
    default:
        return (led_rgb_t){0, 0, 0};
    }
}

uint8_t led_ws2812_level(uint8_t brightness)
{
    if (brightness == 0) return 0;
    if (brightness > 100) brightness = 100;
    unsigned level = (255U * brightness * brightness + 5000) / 10000;
    return (uint8_t)(level ? level : 1);
}

led_rgb_t led_apply_level(led_rgb_t color, uint8_t level)
{
    return (led_rgb_t){
        (uint8_t)((color.r * level + 127) / 255),
        (uint8_t)((color.g * level + 127) / 255),
        (uint8_t)((color.b * level + 127) / 255),
    };
}

// ------------------------------------------------------------------- encoder ---

// The standard quadrature (Gray code) transition table, indexed by
// (previous A:B << 2) | new A:B. A changing first is clockwise (+1), matching LILYGO's
// pin map ("Clockwise A").
static const int8_t k_quadrature[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static uint8_t ab(bool a, bool b)
{
    return (uint8_t)((a ? 2 : 0) | (b ? 1 : 0));
}

void led_encoder_init(led_encoder_t *encoder, bool a, bool b)
{
    *encoder = (led_encoder_t){.state = ab(a, b), .candidate = ab(a, b), .steps = 0};
}

int led_encoder_update(led_encoder_t *encoder, bool a, bool b)
{
    uint8_t sample = ab(a, b);
    if (sample != encoder->candidate) {
        encoder->candidate = sample; // Count it only if the next sample agrees
        return 0;
    }
    if (sample == encoder->state) return 0;
    int steps = encoder->steps + k_quadrature[(encoder->state << 2) | sample];
    encoder->state = sample;
    if (sample != 0 && sample != 3) {
        encoder->steps = (int8_t)(steps > 2 ? 2 : steps < -2 ? -2 : steps);
        return 0;
    }
    // At rest: a full detent is two transitions in the same direction.
    encoder->steps = 0;
    return steps >= 2 ? 1 : steps <= -2 ? -1 : 0;
}

// -------------------------------------------------------------------- button ---

void led_button_init(led_button_t *button, bool pressed, uint64_t now_ms)
{
    *button = (led_button_t){
        .raw = pressed,
        .pressed = pressed,
        // A knob held at start-up (to enter the EspHub Bootloader) does nothing
        // until it is released.
        .long_reported = pressed,
        .raw_since = now_ms,
        .press_at = now_ms,
    };
}

led_btn_event_t led_button_update(led_button_t *button, bool pressed, uint64_t now_ms)
{
    if (pressed != button->raw) {
        button->raw = pressed;
        button->raw_since = now_ms;
    }
    if (button->raw != button->pressed && now_ms - button->raw_since >= LED_BTN_DEBOUNCE_MS) {
        button->pressed = button->raw;
        if (button->pressed) {
            button->press_at = now_ms;
            button->long_reported = false;
        } else if (!button->long_reported) {
            return LED_BTN_CLICK;
        }
    }
    if (button->pressed && !button->long_reported && now_ms - button->press_at >= LED_BTN_LONG_PRESS_MS) {
        button->long_reported = true;
        return LED_BTN_LONG_PRESS;
    }
    return LED_BTN_NONE;
}

// ---------------------------------------------------------------------- knob ---

void led_knob_init(led_knob_t *knob, bool pressed, uint64_t now_ms)
{
    led_button_init(&knob->button, pressed, now_ms);
}

led_knob_actions_t led_knob_update(led_knob_t *knob, bool pressed, int detents, uint64_t now_ms)
{
    led_knob_actions_t actions = {.button = led_button_update(&knob->button, pressed, now_ms)};
    if (detents == 0) return actions;
    if (knob->button.pressed) {
        actions.hue_detents = detents;
        // Press and turn: releasing the knob afterwards is not a click, and holding
        // it longer is not a long press.
        knob->button.long_reported = true;
    } else {
        actions.brightness_detents = detents;
    }
    return actions;
}

// ------------------------------------------------------------------ settings ---

void led_settings_next_effect(led_settings_t *settings)
{
    settings->effect = (led_effect_t)((settings->effect + 1) % LED_EFFECT_COUNT);
}

static void show_color(led_settings_t *settings)
{
    // A new color is only visible in an effect that uses it.
    if (!led_effect_uses_color(settings->effect)) {
        settings->effect = LED_EFFECT_SOLID;
    }
}

void led_settings_next_color(led_settings_t *settings)
{
    settings->color = led_palette_next(settings->color);
    show_color(settings);
}

void led_settings_turn_brightness(led_settings_t *settings, int detents)
{
    int value = settings->brightness + detents * LED_BRIGHTNESS_STEP;
    settings->brightness = (uint8_t)(value < 0 ? 0 : value > 100 ? 100 : value);
}

void led_settings_turn_hue(led_settings_t *settings, int detents)
{
    if (detents == 0) return;
    settings->color = led_color_rotate_hue(settings->color, detents * LED_HUE_STEP_UNITS);
    show_color(settings);
}

bool led_settings_apply_knob(led_settings_t *settings, const led_knob_actions_t *actions)
{
    led_settings_t before = *settings;
    if (actions->button == LED_BTN_CLICK) {
        led_settings_next_effect(settings);
    } else if (actions->button == LED_BTN_LONG_PRESS) {
        led_settings_next_color(settings);
    }
    led_settings_turn_brightness(settings, actions->brightness_detents);
    led_settings_turn_hue(settings, actions->hue_detents);
    return memcmp(&before, settings, sizeof(before)) != 0;
}

static bool fail(char *err, size_t err_len, const char *message)
{
    if (err && err_len) snprintf(err, err_len, "%s", message);
    return false;
}

bool led_settings_apply_json(led_settings_t *settings, const char *json, char *err, size_t err_len)
{
    cJSON *root = cJSON_Parse(json);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return fail(err, err_len, "expected a JSON object");
    }
    led_settings_t next = *settings;
    bool ok = true;
    const cJSON *item;

    if ((item = cJSON_GetObjectItemCaseSensitive(root, "next"))) {
        const char *what = cJSON_GetStringValue(item);
        if (what && strcmp(what, "effect") == 0) {
            led_settings_next_effect(&next);
        } else if (what && strcmp(what, "color") == 0) {
            led_settings_next_color(&next);
        } else {
            ok = fail(err, err_len, "next must be \"effect\" or \"color\"");
        }
    }
    if (ok && (item = cJSON_GetObjectItemCaseSensitive(root, "effect"))) {
        if (!led_effect_parse(cJSON_GetStringValue(item), &next.effect)) {
            ok = fail(err, err_len, "unknown effect");
        }
    }
    if (ok && (item = cJSON_GetObjectItemCaseSensitive(root, "color"))) {
        if (!led_color_parse(cJSON_GetStringValue(item), &next.color)) {
            ok = fail(err, err_len, "color must be #rrggbb");
        }
    }
    if (ok && (item = cJSON_GetObjectItemCaseSensitive(root, "brightness"))) {
        double v = cJSON_GetNumberValue(item);
        if (!cJSON_IsNumber(item) || v < 0 || v > 100) {
            ok = fail(err, err_len, "brightness must be 0..100");
        } else {
            next.brightness = (uint8_t)(v + 0.5);
        }
    }
    if (ok && (item = cJSON_GetObjectItemCaseSensitive(root, "sound"))) {
        if (!cJSON_IsBool(item)) {
            ok = fail(err, err_len, "sound must be true or false");
        } else {
            next.sound = cJSON_IsTrue(item);
        }
    }
    cJSON_Delete(root);
    if (ok) *settings = next;
    return ok;
}

int led_status_json(const led_settings_t *settings, const led_status_info_t *info, char *buf, size_t len)
{
    char color[8];
    led_color_to_hex(settings->color, color);
    int n = snprintf(buf, len, "{\"board\":\"%s\",\"leds\":%d,\"effect\":\"%s\",\"effects\":[", info->board,
                     LED_RING_COUNT, led_effect_id(settings->effect));
    for (int i = 0; i < LED_EFFECT_COUNT && n >= 0 && (size_t)n < len; ++i) {
        n += snprintf(buf + n, len - n, "%s{\"id\":\"%s\",\"label\":\"%s\",\"color\":%s}", i ? "," : "",
                      k_effects[i].id, k_effects[i].label, k_effects[i].uses_color ? "true" : "false");
    }
    if (n >= 0 && (size_t)n < len) {
        n += snprintf(buf + n, len - n, "],\"palette\":[");
    }
    for (int i = 0; i < LED_PALETTE_SIZE && n >= 0 && (size_t)n < len; ++i) {
        char hex[8];
        led_color_to_hex(led_palette[i], hex);
        n += snprintf(buf + n, len - n, "%s\"%s\"", i ? "," : "", hex);
    }
    if (n >= 0 && (size_t)n < len) {
        n += snprintf(buf + n, len - n,
                      "],\"color\":\"%s\",\"brightness\":%u,\"sound\":%s,\"ip\":\"%s\",\"hub\":%s}", color,
                      (unsigned)settings->brightness, settings->sound ? "true" : "false", info->ip,
                      info->hub_connected ? "true" : "false");
    }
    return n;
}
