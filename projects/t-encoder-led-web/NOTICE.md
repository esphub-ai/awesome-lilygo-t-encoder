# Notice

T-Encoder LED Web is an EspHub project, not a port: no upstream source file is copied. The board details in `led_web/led_board.h` and `led_web/led_board.c` come from LILYGO:

- [Xinyuan-LilyGO/T-Encoder](https://github.com/Xinyuan-LilyGO/T-Encoder/tree/05fe9fc8402d571215da870d74b911836897fb54) at commit `05fe9fc8402d571215da870d74b911836897fb54`, MIT License, Copyright (c) 2021 Xinyuan-LilyGO:
  - `example/base_WS2812C/base_WS2812C.ino`: two WS2812 LEDs on GPIO25 in GRB order, encoder A/B/button on GPIO36/37/38, buzzer on GPIO19, two encoder transitions per detent (`ROTARY_ENCODER_STEPS 2`).
  - `schematic.pdf`: the 10 kΩ pull-ups on the encoder pins and the buzzer's S8050 driver.
- The T-Encoder pin map on LILYGO's product page, https://lilygo.cc/products/t-encoder-esp32 ("WS2812 RGB LED Data IO25", "Clockwise A", "Counterclockwise B", "Press down C").

The upstream examples use the AiEsp32RotaryEncoder library (GPL-2.0), bundled in that repository under `lib/`. None of its code is used here; the encoder decoder in `led_web/led_logic.c` is written from the standard quadrature transition table.
