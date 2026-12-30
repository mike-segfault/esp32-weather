# esp32-weather

Real-time weather display for the ELEGOO 2.8-inch ESP32 touchscreen (CYD, "Cheap Yellow Display").

![Simulated screenshots of the ZIP, Now and 3-Day pages, plus error messages](docs/screenshots.png)

## How it works
- Connects to Wi-Fi and pulls weather from [Open-Meteo](https://open-meteo.com) every 10 minutes.
- Tabs: 
    - **Now** 
    - **3-Day** 
    - **ZIP**
- Enter a US ZIP on the keypad to change location. [Zippopotam.us](https://zippopotam.us) turns it into coordinates, which are saved to flash.

## Setup
1. Copy `include/secrets.example.h` to `include/secrets.h` and fill it in (2.4 GHz Wi-Fi only).
2. Install [PlatformIO](https://platformio.org/install).
3. Plug in the board. The port is found automatically; if it picks the wrong one, add `--upload-port COM#` (# being whichever COM port it's on, can check with **Device Manager** > **Ports (COM & LPT)**).

## Flashing
```
pio run -t upload
pio device monitor
```
If the upload is stuck on `Connecting...`, hold the **BOOT** button and simultaneously tap the **RESET** button, release **BOOT**, then upload again. Tap the **RESET** button afterwards if the screen stays blank.

If taps are off, adjust the `TS_MIN`/`TS_MAX` values in `src/main.cpp`. The serial monitor prints each tap's coordinates.
