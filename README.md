# awesome-lilygo-t-encoder

EspHub projects and firmware examples for LILYGO T-Encoder series.

## Supported Boards

| Board ID | Model | SoC | Flash | PSRAM |
|---|---|---|---|---|
| `lilygo/t-encoder` | LILYGO T-Encoder | `esp32` (ESP32-PICO-V3-02) | 8 MB (Quad) | 2 MB (Quad) |

The T-Encoder has no USB-serial chip. Its USB-C port carries the ESP32's UART, so flashing and the serial console need the T-U2T USB-to-TTL adapter that LILYGO sells with it.

## Projects (0)

No native ESP-IDF projects yet. Arduino and PlatformIO-Arduino examples are not carried in this repository; projects added here are native ESP-IDF apps.

| Slug | Name | Boards | EspHub Project ID |
|---|---|---|---|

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
