# Project progress

Updated: 2026-12-24

## Current project state

- ESP32-S3 web radio has working TFT display and PCM5102 I2S audio output.
- Firmware includes persisted SD music/web-radio modes. Startup restores the saved mode; current device log shows saved mode `0`, SD music.
- The TFT board in the user photo includes a microSD socket and a separate SD signal header.
- Firmware SD pin assignments are CS GPIO 15, SCK GPIO 16, MISO GPIO 17, MOSI GPIO 18. TFT uses GPIO 10–14; DAC uses I2S GPIO 4–6.
- The user confirms the microSD card is readable in a laptop and has MP3 files.
- SD music playback now produces audio. The SD card had been wired incorrectly at `SD_CS`; correcting that connection fixed card communication.
- Latest boot log shows LittleFS corruption (`Corrupted dir pair`, mount error -84). SD mounts and plays independently; station-cache startup now skips LittleFS access when its mount fails. No automatic format is performed.
- Startup volume is 8/20, and the playback display uses a monochrome amber palette without a spectrum or status row.
- User flashed the current firmware after the maintainability pass and confirmed that everything works.

## Confirmed runtime evidence

Before the wiring correction, the device entered SD mode but failed the first SPI command (`CMD0`) before filesystem mounting. The user found and corrected an incorrectly connected `SD_CS` wire. They then confirmed that audio plays from SD.

## Current code changes

- Added serial diagnostics for restored mode, SD pins, MISO idle level, card type/capacity, and MP3 count.
- Reduced SD SPI frequency from 20 MHz to 4 MHz.
- Supports MP3, WAV, AAC/M4A, FLAC, OGG, and Opus extensions using the pinned audio decoder.
- Added newline-delimited serial shell commands for status, mode, playback, track/station navigation, volume, and file listing.
- Added default-on shuffle with a random SD starting track per boot and random next-track selection.
- Changed EOF handling to advance from the main loop after the decoder callback returns.
- Corrected EOF hook to `audio_eof_mp3()`; the pinned library uses this callback for local files and reserves `audio_eof_stream()` for web streams.
- Suppressed serial prompts for empty lines to avoid prompt spam in the monitor.
- The pre-maintenance firmware build passed. The EOF and serial-input changes were not confirmed uploaded to the device.
- Guarded station-cache initialization when LittleFS is unavailable.
- Playback UI uses monochrome amber/orange, current track title, and volume bar. Removed on-screen status and spectrum analyzer; startup volume is 40% (8/20).
- Removed the early startup draw of the default `Raagam` title so first playback title is drawn after mode/file selection.
- Refreshed README to match current wiring, setup, controls, code layout, and storage behavior. Added a Makefile for setup/check/build/upload/monitor/clean.
- Moved serial input echo and line editing into `src/serial_shell.cpp`; command behavior remains in `src/main.cpp`.
- Removed the unused display status function left after removing the on-screen status row.
- Shuffle and deferred EOF advance were included in the last confirmed successful pre-maintenance build.
- User confirmed the diagnostic firmware plays SD audio after correcting `SD_CS`.

## Next steps

1. Preserve the corrected SD_CS wiring: TFT SD header CS → ESP32 GPIO 15.
2. Flash and test automatic advance, shuffle, shell controls, and pause/resume.
3. Confirm supported codecs on the actual card; decoder support may vary by file encoding/profile.

The maintainability pass was confirmed on hardware after the user flashed it. `git diff --check` and `make help` passed; a fresh build could not complete in this environment because PlatformIO's default core directory was read-only and the project-local retry could not download the toolchain.

## Scope for this phase

Test the serial shell and supported codecs on the actual card. The library's I2S output is 16-bit; source files are not upsampled or transcoded to higher quality.
