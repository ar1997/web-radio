# Web Radio — ESP32-S3 Internet Radio

An ESP32-S3 internet radio with an I2S DAC, TFT display, and KY-040 rotary encoder. Development is incremental: preserve working playback while adding controls, station navigation, JSON configuration, and a redesigned UI.

## Hardware

| Component | Details |
|---|---|
| MCU | Edgehax ESP32-S3 PRO, 16 MB flash, 8 MB PSRAM |
| Display | ST7735, 1.8-inch, 128×160 TFT |
| DAC | PCM5102 I2S |
| Input | KY-040 rotary encoder (integration pending) |

### Current wiring

**PCM5102**

| DAC pin | ESP32-S3 |
|---|---:|
| VIN | 3V3 |
| GND | GND |
| BCK | GPIO 4 |
| LRC / WSEL | GPIO 5 |
| DIN | GPIO 6 |
| MCK | Not connected |

**ST7735**

| TFT pin | ESP32-S3 |
|---|---:|
| GND | GND |
| VCC | 5V (current wiring; check module J1 setting) |
| BL | 5V currently being tested; previously 3V3 |
| CLK / SCLK | GPIO 14 |
| DIN / MOSI | GPIO 13 |
| CS | GPIO 10 |
| D/C | GPIO 11 |
| RST | GPIO 12 |

KY-040 GPIO assignments are TBD. Confirm the exact board pinout before selecting pins. ESP32 GPIO uses 3.3V logic; never apply 5V to GPIO pins. Confirm the TFT module's voltage-selection jumper and backlight circuitry before changing power wiring.

## Software

- PlatformIO Core
- Arduino framework / ESP32
- `ESP32-audioI2S`
- Adafruit GFX and ST7735 libraries
- C++ firmware
- JSON station configuration (planned)

Keep the current `platformio.ini` platform version pinned until audio/I2S compatibility is deliberately re-tested.

## Project layout

```text
web-radio/
├── include/
│   ├── display.h
│   ├── wifi_manager.h
│   ├── secrets.h              # local only; never commit
│   └── secrets.example.h      # safe template
├── src/
│   ├── main.cpp               # application orchestration
│   ├── display.cpp            # TFT rendering
│   ├── wifi_manager.cpp       # Wi-Fi connection/retry
│   ├── input.cpp              # planned: KY-040 events
│   ├── radio.cpp              # planned: audio playback/status
│   └── station_config.cpp     # planned: JSON parsing/model
├── data/
│   └── stations.json          # planned
├── platformio.ini
├── Makefile
├── README.md
└── .gitignore
```

The tree shows the intended structure; planned files may not exist yet.

## Setup and usage

If PlatformIO is not installed, one option on Arch Linux is:

```bash
python -m venv .venv
source .venv/bin/activate
pip install platformio
```

If you already use PlatformIO through `pipx`, keep using that installation; no second installation is needed.

1. Create local credentials from the template:

   ```bash
   cp include/secrets.example.h include/secrets.h
   $EDITOR include/secrets.h
   ```

2. Set your Wi-Fi SSID and password in `include/secrets.h`.
3. Connect the ESP32-S3 to the PROG USB-C port.
4. Run:

   ```bash
   make setup
   make build
   make upload
   make monitor
   ```

Serial monitor defaults to `/dev/ttyUSB0` at 115200 baud. Override as needed:

```bash
make upload PORT=/dev/ttyACM0
make monitor PORT=/dev/ttyACM0 BAUD=115200
```

| Command | Purpose |
|---|---|
| `make help` | Show targets |
| `make setup` | Check PlatformIO and create local secrets if absent |
| `make check` | Check tools and required local files |
| `make build` | Compile firmware |
| `make upload` | Upload firmware |
| `make monitor` | Open serial monitor |
| `make clean` | Clean PlatformIO build output |

Direct PlatformIO commands also work: `pio run`, `pio run -t upload`, and `pio device monitor -p /dev/ttyUSB0 -b 115200`.

## Secrets and Git hygiene

- `include/secrets.h` contains local Wi-Fi credentials and must remain untracked.
- `.pio/`, `.venv/`, `venv/`, and build outputs must remain untracked.
- `include/secrets.example.h` is safe to commit because it contains placeholders only.
- Never put real credentials in commits, issues, logs, or screenshots.
- If a real password was ever pushed, rotate it; `.gitignore` does not erase Git history.

Verify ignore rules:

```bash
git check-ignore -v .pio venv include/secrets.h
```

## Intended user experience

### Startup and connection status
- Replace the fixed `LIVE` label with a real state: `OFFLINE`, `CONNECTING`, or `PLAYING`.
- Track Wi-Fi connectivity separately from internet/stream playback.
- Show `STATUS` and its value on one line.

### Rotary encoder and volume
- Rotation changes volume in normal playback mode.
- Volume has 21 steps (`0`–`20`).
- Startup volume is 45% of the range, rounded to step `9` of `20`.
- One click enters the current station-list browsing mode.
- While browsing, rotation selects a station.
- Apply the selected station 2 seconds after rotation stops.
- Double-click switches to the next station list/category.
- Debounce and click timing must prevent a double-click being treated as two single-clicks.

### Playback UI
- Show station name and current connection/playback state.
- Put status on one line.
- Show numeric volume only; remove the volume bar.
- Avoid unnecessary full-screen redraws.

### Screensaver
- After 10 seconds without input while audio is playing, enter screensaver mode.
- Show the channel name at the top.
- Draw one audio scope trace between two horizontal lines.
- Use logarithmic amplitude scaling and smoothing.
- Show Wi-Fi and internet/stream indicators at the bottom; cross out each unavailable indicator.
- Encoder interaction exits the screensaver.

### Dynamic station lists and JSON
- Keep station/list metadata in JSON, not hardcoded into UI/input logic.
- Parse JSON in a dedicated module.
- Support multiple station lists/categories.
- Include list name, station name, stream URL, format/codec, and optional metadata.
- Validate required fields and handle malformed or missing JSON gracefully.
- Allow adding stations without changing navigation logic.

## TODO roadmap

### 0. Repository and baseline
- [ ] Confirm `main` is pushed and working tree is clean.
- [ ] Keep credentials, `.pio/`, and Python virtual environments out of Git.
- [ ] Add `Makefile` and `include/secrets.example.h`.
- [ ] Verify clean build/upload using Makefile.
- [ ] Record a known-good firmware baseline/tag.

### 1. KY-040 rotary encoder
- [ ] Identify encoder pins: CLK, DT, SW, VCC, GND.
- [ ] Select safe, available ESP32-S3 GPIOs after checking board pinout.
- [ ] Wire encoder and verify idle voltage levels.
- [ ] Implement quadrature rotation detection.
- [ ] Implement switch debounce.
- [ ] Implement single-click and double-click event detection.
- [ ] Test direction, missed steps, bounce, and fast rotation.
- [ ] Keep input handling non-blocking; avoid long `delay()` calls.

### 2. Volume control
- [ ] Define 21 steps (`0`–`20`).
- [ ] Set initial volume to 45% (nearest step: `9/20`).
- [ ] Map steps to the audio library's volume range.
- [ ] Update audio volume only when the step changes.
- [ ] Display numeric volume; remove volume bar.
- [ ] Test min/max, startup volume, and clamping behavior.

### 3. Radio/audio module and connection state
- [ ] Extract audio playback into `radio.cpp` / `radio.h`.
- [ ] Expose non-blocking `radioBegin`, `radioLoop`, and status accessors.
- [ ] Track Wi-Fi separately from internet/stream state.
- [ ] Add states: offline, Wi-Fi connecting, Wi-Fi connected, stream connecting, playing, stream error/retrying.
- [ ] Handle stream disconnects and reconnects.
- [ ] Keep callbacks lightweight and safe.

### 4. TFT UI redesign
- [ ] Replace fixed `LIVE` label with actual connection/playback state.
- [ ] Put `STATUS` and value on one line.
- [ ] Remove volume bar.
- [ ] Rework layout and typography for 128×160 landscape.
- [ ] Separate UI rendering from application state.
- [ ] Redraw only changed regions where practical.

### 5. Screensaver and audio scope
- [ ] Add 10-second inactivity timeout while playing.
- [ ] Exit screensaver on encoder interaction.
- [ ] Draw station name at top.
- [ ] Draw two horizontal boundaries and one scope trace.
- [ ] Obtain amplitude samples through a supported audio-library hook/method.
- [ ] Apply logarithmic scaling and smoothing.
- [ ] Draw Wi-Fi and internet/stream indicators at bottom.
- [ ] Cross out unavailable indicators.
- [ ] Ensure scope rendering does not starve audio playback.

### 6. Station browsing and list interaction
- [ ] Define UI states: playback, station browsing, list/category selection, screensaver.
- [ ] Single-click enters station browsing.
- [ ] Rotation browses stations in active list.
- [ ] Apply highlighted station 2 seconds after last rotation.
- [ ] Double-click changes active list/category.
- [ ] Define behavior for clicks while browsing and empty lists.
- [ ] Ensure double-click is not interpreted as two single-clicks.
- [ ] Show pending station before applying it.
- [ ] Stop/release old stream cleanly before starting the new one.

### 7. JSON station configuration
- [ ] Define and document JSON schema.
- [ ] Add `station_config.cpp` / `station_config.h`.
- [ ] Add `data/stations.json`.
- [ ] Choose storage/loading approach (embedded, LittleFS, or other).
- [ ] Validate URLs, list names, station names, and required fields.
- [ ] Handle malformed/missing configuration with a safe fallback.
- [ ] Add stations without changing navigation code.

### 8. Reliability and polish
- [ ] Test Wi-Fi loss/recovery.
- [ ] Test stream server disconnect/recovery.
- [ ] Test repeated station changes.
- [ ] Test long playback and memory stability.
- [ ] Test UI responsiveness during audio playback.
- [ ] Document wiring, build, upload, and troubleshooting.
- [ ] Preserve a known-good build before major refactors.

## Development principles

- Make one small change at a time; build and test after each change.
- Keep audio playback non-blocking; avoid long delays in the main loop.
- Centralize pins and station settings.
- Keep input, UI, Wi-Fi, audio, and JSON parsing in separate modules.
- Never commit credentials.
