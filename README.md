# awesome-lilygo-t-encoder

EspHub projects and firmware examples for LILYGO T-Encoder series.

## On EspHub

[EspHub](https://esphub.ai) gives coding agents such as Claude Code, Codex, and Cursor MCP tools to build, wirelessly OTA-flash, roll back, and remotely access ESP32 boards. The projects in this repository are published to the EspHub catalog and can be installed over the air.

- **Board pages:** [LILYGO T-Encoder](https://esphub.ai/boards/lilygo/t-encoder)
- **Project pages:** [T-Encoder LED Web](https://esphub.ai/projects/t-encoder-led-web)
- **Browse:** [All LILYGO boards](https://esphub.ai/boards/lilygo) · [All ESP32 boards](https://esphub.ai/boards) · [All projects](https://esphub.ai/projects)

## Supported Boards

| Board ID | Model | SoC | Flash | PSRAM |
|---|---|---|---|---|
| `lilygo/t-encoder` | LILYGO T-Encoder | `esp32` (ESP32-PICO-V3-02) | 8 MB (Quad) | 2 MB (Quad) |

The T-Encoder has no USB-serial chip. Its USB-C port carries the ESP32's UART, so flashing and the serial console need the T-U2T USB-to-TTL adapter that LILYGO sells with it.

## Projects (1)

| Slug | Name | Boards | EspHub Project ID |
|---|---|---|---|
| [t-encoder-led-web](projects/t-encoder-led-web) | T-Encoder LED Web | `lilygo/t-encoder` | `fdc34df1-094b-4d6c-a9b3-8050b7d77328` |

### LILYGO examples not carried

LILYGO's own T-Encoder examples are Arduino/PlatformIO sketches, so they are not carried here; projects in this repository are native ESP-IDF apps.

| Upstream | Path | Licence | What it does |
|---|---|---|---|
| [Xinyuan-LilyGO/T-Encoder](https://github.com/Xinyuan-LilyGO/T-Encoder/tree/05fe9fc8402d571215da870d74b911836897fb54) `05fe9fc` | `src/main.cpp`, `example/base` | MIT (AiEsp32RotaryEncoder under `lib/` is GPL-2.0) | Encoder test for the earlier board with discrete RGB LEDs on GPIO27/25/26: green on clockwise, red on counter-clockwise, buzzer on press |
| same | `example/base_WS2812C` | MIT (same library) | The same test for the current board with two WS2812 LEDs on GPIO25 |
| same | `example/EspNow_test/T-Encoder_Broadcast`, `T-Encoder_Unicast` | MIT (same library) | ESP-NOW remote dimmer for a LILYGO T-Color receiver: turn for brightness, press for on/off (earlier discrete-LED board) |

## Local Validation & Build

```bash
npm run validate
npm test
python3 scripts/build.py --all --out dist
```

## Return to EspHub Bootloader

Hold the listed button while powering on the board, or while pressing RESET. Keep it pressed until the application samples it at startup.

| Board | Button |
|---|---|
| `lilygo/t-encoder` | Encoder knob pressed down (IO38) |

For an in-app **Return to EspHub Bootloader** action, include `eh_agent.h` and call `eh_enter_bootloader()` after `eh_agent_start()` succeeds. The device restarts on success. If the call returns an error, report it in the application.
