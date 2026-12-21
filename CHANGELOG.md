# Changelog

## Unreleased

### Fixed

- Receive: check the preamble byte, reject unknown mode codes before changing any
  state and ignore out-of-range temperatures (including a Fahrenheit underflow).
- Transmit: send horizontal swing as off (`0xE0` in byte 2), like the original remote.
  It was sent as 0, which means on. Not yet confirmed on a real unit.
- Receive: ignore frames with a mode that is disabled by `supports_cool` or
  `supports_heat`, and check the frame length before looking for an inverted signal.
- A target temperature outside the range is now limited in the entity too, not only in the
  frame, so the shown value is the one that was sent.
- Dry mode now sends and reads the target temperature; only fan-only sends 0.

### Changed

- **Breaking:** `supports_heat` is now `false` by default, because heat mode is experimental
  and missing on cooling-only units. Set `supports_heat: true` if your unit can heat.
- `supports_heat_cool` is rejected with an explanation; it was accepted and had no effect.
- Receive: a frame with a disabled mode is now logged as a warning that names the option.
- Require ESPHome 2026.12.0 or newer (was 2025.11.0); older versions are rejected when the
  configuration is validated. The locked ESPHome is 2026.12.1. The
  `uv` environments exclude Intel macOS, where ESPHome 2026.12 has conflicting `cryptography` pins.
- Heat-mode notice is logged at debug level instead of info.
- `test_device.yaml` sets `receiver_id`, so the receive path is part of the test build,
  and uses `esphome: build_flags` instead of the deprecated `platformio_options`.
- Compiler warnings fixed, transmit buffer is reserved up front.

### Development

- Add a host test for the IR encoder and decoder (`tests/run.sh`).
- Add a GitHub Actions workflow with the codec test, the type check and both test builds.
- Fix the pyright import error caused by the local `esphome/` folder.
- README and `test_device.yaml`: set `inverted: true` on the receiver pin.

## [2.0.1](https://github.com/smazurov/esphome-ykh531e/releases/tag/v2.0.1)

### Fixed

- Fix compilation with ESPHome 2026.10+ after `ClimateIR::supports_heat_` is
  replaced by a mode mask. Query the base class's traits instead of its storage
  fields, retaining support for ESPHome 2025.11.0 and newer.
- Synchronize Python package metadata with the release version.

### Development

- Update the locked ESPHome dependency to 2026.10.2.
- Add an ESP8266 test configuration covering heat disabled and enabled.
- Document release pinning, external-component cache refresh and upgrade checks.

No climate YAML changes are required. For default-branch sources, temporarily set
`refresh: 0s` to fetch the fix before rebuilding, or pin `@v2.0.1`. See the
[upgrade instructions](README.md#compatibility) and the
[upstream API migration](https://github.com/esphome/esphome/pull/19580).

## [2.0.0](https://github.com/smazurov/esphome-ykh531e/releases/tag/v2.0.0)

- Require ESPHome 2025.11.0 or newer.
- Replace deprecated climate capability setters with the feature-flags API.
- Add `fatfs-ng` and `littlefs-python` dependencies for ESP-IDF builds.
- Enable deprecation errors in the test build and non-blocking IR transmission.

## [1.0.0](https://github.com/smazurov/esphome-ykh531e/releases/tag/v1.0.0)

- Package the YKH531E protocol implementation as an external component.
- Advertise auto mode instead of combined heat/cool mode.
- Add Fahrenheit transmission and improve fan/dry mode handling.
- Address ESPHome schema deprecations.
