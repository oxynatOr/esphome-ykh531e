# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an ESPHome custom component for the YKH531E air conditioner remote control. The component implements IR communication to control compatible AC units (tested on Frigidaire FHPC102AC1).

## Development Commands

### Python Environment
- Use `uv` for all Python package management
- Install dependencies: `uv sync`
- Run Python commands: `uv run <command>`

### ESPHome Testing
- Build in Docker with named cache volumes (never `--no-cache`, never prune or delete the volumes). Mount the project read-only and work on a copy inside the container:
  `docker run --rm --entrypoint sh -v "${PWD}:/src:ro" -v ykh531e-esphome-cache:/cache -e PLATFORMIO_CORE_DIR=/cache/platformio -e ESPHOME_DATA_DIR=/cache/data ghcr.io/esphome/esphome:2026.12.1 -c "cp -r /src /build && cd /build && esphome compile test_device.yaml"`
- Always name the image tag (the version in `uv.lock`): a local `latest` can be older than the required ESPHome. The same tag is in `.github/workflows/ci.yml` and the README
- Also compile `test_device_esp8266.yaml` (ESP01 1 MB, heat disabled and enabled) the same way
- Upload and logs need the device and are run by the user: `uv run esphome upload test_device.yaml`, `uv run esphome logs test_device.yaml`

### Codec Test
- Host test of the IR encoder/decoder against stubs in `tests/stubs` (seconds, no toolchain):
  `docker run --rm --entrypoint sh -v "${PWD}:/src:ro" ghcr.io/esphome/esphome:2026.12.1 /src/tests/run.sh`
- Run it after every change to `ykh531e.cpp` or `ykh531e.h`; it does not replace the compile of both test devices

### CI
- `.github/workflows/ci.yml` runs the codec test, the type check and compiles both test devices on pull requests and on `main`

### Type Checking
- Run type checking: `uv run --with pyright pyright` (configured with relaxed rules in pyproject.toml)

## Architecture

### Component Structure
The component follows ESPHome's standard custom component pattern:

- `esphome/components/ykh531e/` - Main component directory
  - `__init__.py` - Empty file (component auto-discovery)
  - `climate.py` - ESPHome Python integration code (config schema, code generation)
  - `ykh531e.h` - C++ header with protocol constants and class definition
  - `ykh531e.cpp` - C++ implementation with IR encoding/decoding logic

### IR Protocol Implementation
The component extends `climate_ir::ClimateIR` base class and implements the YKH531E IR protocol:

- Protocol constants defined in header (timings, codes, temperature ranges)
- Temperature encoding supports both Celsius and Fahrenheit
- Supports fan speeds (low/medium/high/auto), swing (vertical only), and multiple modes
- Protocol constraints enforced (e.g., auto mode requires auto fan speed)

### Test Configuration
`test_device.yaml` provides a complete ESPHome configuration for testing:
- Uses ESP32 with ESP-IDF framework
- Configures IR transmitter (GPIO14) and receiver (GPIO27)
- Includes the custom component via `external_components` with local path
- Sets up climate entity with component platform

### Build System
- `pyproject.toml` only manages the development environment; there is no build backend and no wheel. Users get the component through `external_components`
- Configured for Python 3.12+
- ESPHome 2026.12.0+ dependency (`uv.lock` pins 2026.12.1)

## Component Usage

The component supports standard ESPHome climate features:
- Temperature control (16-32°C range)
- Mode selection (auto/cool/dry/fan/heat*)
- Fan speed control
- Vertical swing toggle
- Sleep preset mode
- Optional Fahrenheit unit configuration

*Heat mode is experimental and may not work on all units.