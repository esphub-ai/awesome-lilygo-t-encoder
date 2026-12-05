// SPDX-License-Identifier: MIT
#include "led_board.h"

#include <stdatomic.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "led_strip.h"

#define ENCODER_SAMPLE_US 1000
#define BUZZER_TIMER LEDC_TIMER_0
#define BUZZER_CHANNEL LEDC_CHANNEL_0
#define BUZZER_MODE LEDC_LOW_SPEED_MODE
#define BUZZER_DUTY_BITS LEDC_TIMER_10_BIT
#define BUZZER_DUTY_ON (1U << (BUZZER_DUTY_BITS - 1)) // 50 %

static const char *TAG = "board";

static led_strip_handle_t s_strip;
static led_encoder_t s_encoder;      // Only touched by the sampling timer
static atomic_int s_detents;         // Filled by the sampling timer, emptied by the LED task
static esp_timer_handle_t s_sample_timer;
static esp_timer_handle_t s_beep_timer;
static bool s_buzzer_ready;

// GPIO36 and GPIO37 can see short low glitches while the radio is active (ESP32
// errata 3.11), so the encoder is sampled and filtered instead of using interrupts.
static void sample_encoder(void *arg)
{
    (void)arg;
    int detent = led_encoder_update(&s_encoder, gpio_get_level(BOARD_ENCODER_A_GPIO),
                                    gpio_get_level(BOARD_ENCODER_B_GPIO));
    if (detent) atomic_fetch_add(&s_detents, detent);
}

static void beep_off(void *arg)
{
    (void)arg;
    ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL);
}

static esp_err_t buzzer_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = BUZZER_MODE,
        .duty_resolution = BUZZER_DUTY_BITS,
        .timer_num = BUZZER_TIMER,
        .freq_hz = 2700,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer);
    if (err != ESP_OK) return err;
    const ledc_channel_config_t channel = {
        .gpio_num = BOARD_BUZZER_GPIO,
        .speed_mode = BUZZER_MODE,
        .channel = BUZZER_CHANNEL,
        .timer_sel = BUZZER_TIMER,
        .duty = 0,
    };
    err = ledc_channel_config(&channel);
    if (err != ESP_OK) return err;
    const esp_timer_create_args_t stop = {.callback = beep_off, .name = "beep"};
    return esp_timer_create(&stop, &s_beep_timer);
}

esp_err_t led_board_init(void)
{
    const gpio_config_t inputs = {
        .pin_bit_mask = (1ULL << BOARD_ENCODER_A_GPIO) | (1ULL << BOARD_ENCODER_B_GPIO) | (1ULL << BOARD_KNOB_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE, // GPIO34-39 have no internal pulls; the board has 10 kΩ
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&inputs);
    if (err != ESP_OK) return err;

    const led_strip_config_t strip = {
        .strip_gpio_num = BOARD_LED_GPIO,
        .max_leds = LED_RING_COUNT,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
    };
    const led_strip_rmt_config_t rmt = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
    };
    err = led_strip_new_rmt_device(&strip, &rmt, &s_strip);
    if (err == ESP_OK) {
        led_strip_clear(s_strip);
    } else {
        ESP_LOGE(TAG, "WS2812 ring unavailable: %s", esp_err_to_name(err));
        s_strip = NULL;
    }

    err = buzzer_init();
    s_buzzer_ready = err == ESP_OK;
    if (!s_buzzer_ready) ESP_LOGE(TAG, "Buzzer unavailable: %s", esp_err_to_name(err));

    led_encoder_init(&s_encoder, gpio_get_level(BOARD_ENCODER_A_GPIO), gpio_get_level(BOARD_ENCODER_B_GPIO));
    const esp_timer_create_args_t sample = {.callback = sample_encoder, .name = "encoder"};
    err = esp_timer_create(&sample, &s_sample_timer);
    if (err == ESP_OK) err = esp_timer_start_periodic(s_sample_timer, ENCODER_SAMPLE_US);
    return err;
}

void led_board_ring_write(const led_rgb_t colors[LED_RING_COUNT])
{
    if (!s_strip) return;
    for (unsigned i = 0; i < LED_RING_COUNT; ++i) {
        led_strip_set_pixel(s_strip, i, colors[i].r, colors[i].g, colors[i].b);
    }
    led_strip_refresh(s_strip);
}

bool led_board_knob_pressed(void)
{
    return gpio_get_level(BOARD_KNOB_GPIO) == 0;
}

int led_board_take_detents(void)
{
    return atomic_exchange(&s_detents, 0);
}

void led_board_beep(uint32_t frequency_hz, uint32_t duration_ms)
{
    if (!s_buzzer_ready) return;
    esp_timer_stop(s_beep_timer); // ESP_ERR_INVALID_STATE when no tone is playing
    ledc_set_freq(BUZZER_MODE, BUZZER_TIMER, frequency_hz);
    ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, BUZZER_DUTY_ON);
    ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL);
    esp_timer_start_once(s_beep_timer, (uint64_t)duration_ms * 1000);
}
