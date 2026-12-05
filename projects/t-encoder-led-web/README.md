# T-Encoder LED Web

Control the LED ring of a LILYGO T-Encoder from its knob, a web page or EspHub. The T-Encoder has no screen; its "light" is the ring around the knob, lit by two WS2812 LEDs on one data line.

## Hardware

| Part | GPIO | Notes |
|---|---|---|
| Encoder A / B | 36 / 37 | Input-only pins with 10 kΩ pull-ups on the board. A changes first when turning clockwise. |
| Encoder push (C) | 38 | Low while pressed, 10 kΩ pull-up. |
| WS2812 LED ring | 25 | Two LEDs, GRB order. |
| Passive buzzer | 19 | Driven through an S8050 transistor, LEDC PWM. |

Sources: LILYGO's pin map on the [product page](https://lilygo.cc/products/t-encoder-esp32) ("WS2812 RGB LED Data IO25", encoder A/B/C on IO36/37/38, buzzer IO19) and [Xinyuan-LilyGO/T-Encoder](https://github.com/Xinyuan-LilyGO/T-Encoder/tree/05fe9fc8402d571215da870d74b911836897fb54) at `05fe9fc`: `example/base_WS2812C/base_WS2812C.ino` (two NeoPixels on GPIO25, `NEO_GRB`, `ROTARY_ENCODER_STEPS 2`) and `schematic.pdf` (pull-ups, buzzer transistor). See `NOTICE.md`.

The `schematic.pdf` in that repository is dated 2021-11-30 and shows an earlier board with two common-anode RGB LEDs on GPIO27/25/26 instead of WS2812s. This project drives the WS2812 board that LILYGO sells now (PCB marked 2022.4.26); on the earlier board GPIO25 is the green LED, so the ring would not show the right colors.

The board has no USB-serial chip. Its USB-C port carries the ESP32's UART, so the first EspHub Bootloader flash and the serial console need LILYGO's T-U2T adapter. After that, EspHub installs updates over Wi-Fi.

## Knob

| Action | Result |
|---|---|
| Click | Next effect: Rainbow, Breathe, Solid, Blink, Candle, Off |
| Hold for 0.7 s | Next palette color. Rainbow, Candle and Off switch to Solid so the color shows. |
| Turn | Brightness, 5 % per detent |
| Press and turn | Hue, 12° per detent (30 detents go once around). Switches to Solid like a palette color. The press is then not a click, and not a hold if the turn starts within 0.7 s. |

The buzzer clicks on a click and a hold unless **Knob sounds** is off. Rainbow shows opposite hues on the two LEDs, and Candle flickers each LED on its own. Settings are saved 2 s after the last change and restored at boot.

The encoder is sampled every 1 ms and a level must be read twice in a row before it counts, so contact bounce and the ESP32's short glitches on GPIO36/37 (errata 3.11, while Wi-Fi is active) do not move the setting. A detent is reported when the contacts come to rest, as two transitions in the same direction.

## Web page

- LAN: `http://<device-ip>/`. The address is logged and sent as a `web_ready` EspHub event when Wi-Fi is up.
- Anywhere: `https://<device-slug>.esphub.sh` through the EspHub tunnel, signed in with the EspHub account that owns the board. The tunnel keeps its buffers in the ESP32-PICO-V3-02's 2 MB PSRAM.

The page shows the knob with its ring in the current effect and color, and polls the board every 2 s, so knob changes show up in the browser.

### API

| Method | Path | Body | Response |
|---|---|---|---|
| `GET` | `/api/state` | | Status JSON |
| `POST` | `/api/state` | `{"effect":"solid","color":"#00ff88","brightness":50,"sound":false}` or `{"next":"effect"}` / `{"next":"color"}`. Absent fields are kept. | Status JSON, or `400` with `{"ok":false,"error":...}` |

Status JSON: `{"board":"T-Encoder","leds":2,"effect":"solid","effects":[...],"palette":[...],"color":"#00ff88","brightness":50,"sound":false,"ip":"192.168.1.42","hub":true}`.

## EspHub

- `devices_send` payloads: `"status"`, `"next"`, or the same object as `POST /api/state`. A message with an ID gets the status JSON as its reply.
- Console command: `led [status|next|effect <name>|color <#rrggbb|next>|brightness <0..100>|sound <on|off>]`.
- Every change is logged with `ESP_LOGI` and sent as an `led_state` event with its source (`knob`, `web`, `esphub` or `command`). Knob turns are reported once the knob has been still for 0.5 s.

## Return to EspHub Bootloader

Hold the knob pressed down while powering on the board or pressing RESET.
