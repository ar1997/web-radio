.PHONY: help setup check build upload monitor clean

PYTHON ?= python3
VENV ?= .venv
PORT ?= /dev/ttyUSB0
BAUD ?= 115200
ENV ?= esp32-s3-devkitc-1
PIO := $(if $(wildcard $(VENV)/bin/pio),$(VENV)/bin/pio,pio)

help:
	@printf '%s\n' \
	  'setup    Create/use PlatformIO and prepare local credentials' \
	  'check    Check project prerequisites' \
	  'build    Compile firmware' \
	  'upload   Compile and flash firmware (PORT=/dev/ttyUSB0)' \
	  'monitor  Open serial monitor (PORT=/dev/ttyUSB0 BAUD=115200)' \
	  'clean    Remove PlatformIO build output'

setup:
	@if ! command -v pio >/dev/null 2>&1 && [ ! -x "$(VENV)/bin/pio" ]; then \
	  $(PYTHON) -m venv "$(VENV)" && "$(VENV)/bin/python" -m pip install platformio; \
	fi
	@$(PIO) pkg install -e "$(ENV)"
	@if [ ! -f include/secrets.h ]; then cp include/secrets.example.h include/secrets.h; \
	  echo 'Created include/secrets.h; add your Wi-Fi credentials.'; \
	else echo 'Keeping existing include/secrets.h'; fi

check:
	@test -f platformio.ini || { echo 'Run this from the project root.'; exit 1; }
	@test -f include/secrets.h || { echo 'Run make setup and configure include/secrets.h.'; exit 1; }
	@$(PIO) --version

build: check
	@$(PIO) run -e "$(ENV)"

upload: check
	@$(PIO) run -e "$(ENV)" -t upload --upload-port "$(PORT)"

monitor: check
	@$(PIO) device monitor -p "$(PORT)" -b "$(BAUD)"

clean:
	@$(PIO) run -e "$(ENV)" -t clean
