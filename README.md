# ESP32-S3 Web Radio and SD Player

Firmware for an Edgehax ESP32-S3 PRO, ST7735 TFT, PCM5102 I2S DAC, KY-040 encoder, and the microSD socket on the TFT board.

## Hardware wiring

Use ESP32-S3 GPIO labels, not header positions. Keep all ESP32 signal levels at 3.3 V.

| Device signal | ESP32-S3 |
|---|---:|
| PCM5102 BCK | GPIO 4 |
| PCM5102 LRC / WSEL | GPIO 5 |
| PCM5102 DIN | GPIO 6 |
| TFT CS / D-C / RST | GPIO 10 / 11 / 12 |
| TFT DIN / CLK | GPIO 13 / 14 |
| TFT SD header CS / SCK / MISO / MOSI | GPIO 15 / 16 / 17 / 18 |
| Encoder CLK / DT / SW | GPIO 7 / 8 / 9 |

Connect grounds. Check the TFT board's voltage selector and power markings before wiring VCC/backlight; do not apply 5 V to ESP32 GPIOs.

## Setup, build, upload

Create `include/secrets.h` from the example and enter Wi-Fi credentials. This file is ignored by Git.

```sh
make setup
# edit include/secrets.h
make build
make upload                 # default /dev/ttyUSB0
make monitor                # 115200 baud
```

Set `PORT=/dev/ttyACM0`, `BAUD=...`, or `ENV=...` to override defaults. PlatformIO commands work directly too; activate `.venv` first if using the project-local install:

```sh
source .venv/bin/activate
pio run
pio run -t upload
pio device monitor -p /dev/ttyUSB0 -b 115200
```

Close the serial monitor before uploading; it holds the serial port.

## Controls

- Triple-click the encoder to choose SD player or web radio. The selected mode is saved in LittleFS; new settings default to SD.
- Rotate to adjust volume (0–20; startup is 8/20). In selection menus, rotate to change the highlighted item.
- SD mode: single-click pauses/resumes, double-click advances, long-press goes previous. Shuffle starts on a random track at boot and is enabled by default.
- Serial CLI at 115200 baud: `help`, `status`, `mode sd|radio`, `play`, `pause`, `resume`, `stop`, `next`, `previous`, `track N`, `shuffle on|off`, `volume N`, `list`.

The SD playlist is scanned once per SD-mode entry and cached in RAM. Supported extensions are MP3, WAV, AAC/M4A, FLAC, OGG, and Opus, subject to the pinned decoder's supported profiles. The audio library outputs 16-bit I2S; it does not upsample or increase a file's bitrate.

## Current playback UI and known storage behavior

The display uses a monochrome amber/orange palette, shows the loaded track or station name, and has a volume bar. Playback status is available through serial `status`.

LittleFS stores mode/station settings and the radio station cache. It is separate from the SD card. If LittleFS reports corruption, the firmware skips station-cache loading and keeps SD playback available; it does not auto-format flash. Formatting LittleFS erases its settings/cache.

## Source layout

| Path | Responsibility |
|---|---|
| `src/main.cpp` | App modes, playback orchestration, CLI commands, encoder actions |
| `src/serial_shell.cpp` | Serial command input, echo, and line editing |
| `src/display.cpp` | TFT drawing and palette |
| `src/rotary_encoder.cpp` | Non-blocking KY-040 event decoding |
| `src/settings_manager.cpp` | LittleFS settings persistence |
| `src/station_manager.cpp` | Station cache, parsing, refresh, getters |
| `src/wifi_manager.cpp` | Wi-Fi connection |
| `src/filesystem_lock.cpp` | Shared filesystem mutex |
| `include/` | Public module headers and local secrets template |
| `data/stations.json` | Local station data source |

PlatformIO versions and decoder dependency are pinned in `platformio.ini`. Keep credentials, `.pio/`, `.pio-core/`, and Python virtual environments out of Git.
