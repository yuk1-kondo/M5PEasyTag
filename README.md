# M5PEasyTag

A multi-screen name-tag / clock / WiFi-setup app for the **M5PaperS3 (PaperColor)** 4.7" E-ink device. Wear it as a neck tag, swipe between screens.

Based on [nananauno/M5PEasyTag](https://github.com/nananauno/M5PEasyTag) — many thanks for the original card-display foundation and the `epdiy` version pin that makes PNG rendering stable on PaperS3.

## Features

Two main screens plus a WiFi setup overlay, navigated by touch:

1. **Name card** — displays `/card.png` from the MicroSD card (falls back to LittleFS, then a built-in default).
2. **Clock** — large `HH:MM` from the on-board RTC (RX8130CE), with date, weekday, and a battery bar. Auto-syncs from NTP once WiFi is configured.
3. **WiFi setup** (long-press to enter) — on-device QWERTY keyboard to enter SSID/password. No phone or captive portal needed. Stores credentials in flash and triggers NTP time sync on success.

**Navigation:**
- Horizontal swipe: toggles between **Card** ↔ **Clock**.
- 1.5-second long-press: enters the **WiFi setup** screen from any screen. Long-press again to return to the previous screen.

E-ink optimised: high-contrast typography, grayscale hierarchy, `epd_quality` for full redraws and `epd_fast` partial refresh while typing.

## Hardware

- M5PaperS3 (PaperColor): ESP32-S3, 4.7" 540×960 16-grayscale E-ink, capacitive touch, microSD slot, RTC (RX8130CE)
- Worn portrait (rotation 2)

## Build & flash

Requires [PlatformIO](https://platformio.org/).

```bash
pio run -e PaperS3 -t upload
# serial monitor
pio device monitor -p /dev/cu.usbmodemXXXX -b 115200
```

## Project layout

```
src/
├── main.cpp                       boot, screen state, swipe handling, RTC/NTP,
│                                  card.png display (inline)
└── screens/
    ├── clock_screen.{h,cpp}       clock UI
    └── wifi_setup_screen.{h,cpp}  QWERTY keyboard + connect logic
```

## Configuration

- WiFi credentials: stored at runtime in NVS (`Preferences` → `wifi` namespace). Set them from the WiFi screen; they persist across reboots.
- RTC trust flag: NVS (`rtc` namespace, key `trusted`). Until the first successful NTP sync, the clock is seeded from the firmware compile time so it is approximately correct out of the box.
- `card.png`: place a 540×960 (portrait) PNG on the MicroSD card root.

## Credits

- Original project: [@nananauno](https://github.com/nananauno) — [M5PEasyTag](https://github.com/nananauno/M5PEasyTag)
- Reference write-up: [Zenn article](https://zenn.dev/nananauno/articles/62d95c3ccad989)
- Drivers: [M5Unified](https://github.com/m5stack/M5Unified), [epdiy](https://github.com/vroland/epdiy)

## License

Inherits the original project's license — see [LICENSE](LICENSE).
