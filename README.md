<h1 align="left">
  ESPHome YKH531E<br>
  <sup><sup><sub>Control air conditioners with the YK-H/531E remote over infrared, from ESPHome and Home Assistant.</sub></sup></sup>
</h1>

[![Status][status-shield]][status-url]
[![Issues][issues-shield]][issues-url]
[![License][license-shield]][license-url]

[Supported devices](#supported-devices) · [Features](#features) · [Quick start](#quick-start) · [Configuration](#configuration) · [Credits](#credits)

`ykh531e` is an **ESPHome external component** (a `climate` platform) for air conditioners that come with the **YK-H/531E** infrared remote.
It sends the remote's codes through an IR LED and, with an IR receiver, also follows what the original remote does:

1. **Transmit.** Mode, target temperature, fan speed, swing and sleep go out as one 13-byte frame with checksum.
2. **Receive** *(optional)*. A receiver on the ESP decodes the frames of the physical remote and updates the climate entity.
3. **Constraints.** The component enforces what the protocol needs, for example auto mode always uses auto fan.

> [!WARNING]
> **Experimental.** Only one unit is confirmed on real hardware, see the table below.
>
> - **Heat mode** is experimental and may not work on your unit. It is off by default, set `supports_heat: true` to try it.
> - **ESPHome versions** other than the ones in the [Compatibility](#compatibility) table are not confirmed yet.

> [!NOTE]
> This project is **not** affiliated with Frigidaire, the makers of the YK-H/531E remote, ESPHome or Espressif Systems.
> It contains **no vendor firmware**: the protocol was worked out by others, see [Credits](#credits).


## Supported devices

| Device | Remote | State | Note |
| --- | --- | --- | --- |
| Frigidaire FHPC102AC1 | YK-H/531E | ✅ | Tested by the original author |
| Other units with the YK-H/531E remote | YK-H/531E | 🧪 | Should work, nobody has reported it yet |

> - ✅ Ran on a real device.
> - 🟡 Ran on a real device, but part of the function is not checked yet.
> - 🧪 Expected to work because it uses the same remote, but nobody has tested it yet.

Tested a unit that is not in the table, also when everything worked? Please [open a device report](https://github.com/smazurov/esphome-ykh531e/issues).


## Features

| Feature | Note |
| --- | --- |
| Temperature 16-32 °C (60-90 °F) | Celsius or Fahrenheit on the wire, see `use_fahrenheit` |
| Modes: auto, cool, dry, fan only | |
| Mode: heat | Experimental, only for units that have it |
| Fan speed: auto, low, medium, high | Protocol constraints are enforced |
| Swing | Vertical only, the hardware has no horizontal swing |
| Preset: sleep | |
| Receive from the original remote | Needs a `remote_receiver` and `receiver_id` on the climate |
| Current temperature and humidity | Through the `sensor` and `humidity_sensor` options of `climate_ir` |

The original author tested the component on one unit (see [Supported devices](#supported-devices)); which single features were checked there is not recorded. A report per feature is welcome.

The rules the component enforces when it sends:

| Mode | Rule |
| --- | --- |
| Auto | Fan speed is auto |
| Dry | Fan speed is low, the temperature is sent |
| Fan only | Fan speed is never auto, the temperature is not sent |

The fan speed a rule forces stays in the climate entity. After dry mode the fan is low until you change it, also when you go back to cool.

The frame bits the component does not know are sent as 0. Horizontal swing (byte 2, bits 21-23) is always sent as off (`0xE0`), like the remote does. If your unit ignores commands, compare a frame of your remote (`dump: all`) with the log of the component and report the difference.


## What you need

- An air conditioner with the **YK-H/531E** remote.
- An **ESP32** or **ESP8266** with an **IR LED** and a driver for it (`remote_transmitter`). An **IR receiver** is optional (`remote_receiver`).
- **ESPHome** 2026.12.0 or newer, or the ESPHome Docker image.


## Quick start

**1. Add the component** to your ESPHome configuration:

```yaml
external_components:
  - source: github://smazurov/esphome-ykh531e
    components: [ykh531e]
```

See [ESPHome External Components](https://esphome.io/components/external_components.html) for more options (a branch, a tag, a local path).

**2. Add the transmitter, optionally the receiver, and the climate entity:**

```yaml
remote_transmitter:
  pin: GPIO14
  carrier_duty_percent: 50%
  non_blocking: true  # ESP32 only: do not stall the main loop while a frame is sent

# Optional: update the climate entity when the original remote is used
remote_receiver:
  pin:
    number: GPIO27
    inverted: true  # common receivers (TSOP, VS1838) pull the pin low on a signal
  id: ir_receiver

climate:
  - platform: ykh531e
    name: "AC Unit"
    receiver_id: ir_receiver  # without this line the receiver is not used
```

**3. Compile and flash** as usual, then control the unit from Home Assistant.

> [!TIP]
> With `remote_receiver` set to `dump: all` the log shows every frame it hears. Compare it with what the component sends to check your unit.


## Configuration

```yaml
climate:
  - platform: ykh531e
    name: "AC Unit"
    supports_cool: true
    supports_heat: false
    use_fahrenheit: false
```

| Option | Default | What it does |
| --- | --- | --- |
| `supports_cool` | `true` | Offer cool mode. From `climate_ir` |
| `supports_heat` | `false` | Offer heat mode (experimental), only for units that can heat |
| `use_fahrenheit` | `false` | Send the temperature in the Fahrenheit field instead of the Celsius one |
| `sensor` | none | Sensor for the current temperature. From `climate_ir` |
| `humidity_sensor` | none | Sensor for the current humidity. From `climate_ir` |
| `transmitter_id` | first transmitter | The `remote_transmitter` to use. From `climate_ir` |
| `receiver_id` | none | The `remote_receiver` to follow. From `climate_ir` |

All other options of an ESPHome `climate` are available too.

> [!NOTE]
> `auto` is the unit's own automatic mode. ESPHome's `heat_cool` mode is not offered, and `supports_heat_cool` is rejected.


## Compatibility

This repository builds against the ESPHome version in `uv.lock` (2026.12.1). The traits are derived from the `climate_ir` base class, so the component does not read its internal `supports_*_` members. ESPHome 2026.10 replaced `ClimateIR::supports_heat_` with a mode mask, see the [upstream migration](https://esphome.io/blog/2026/10/21/esphome-2026-10/#climate-ir-mode-storage). See [CHANGELOG.md](CHANGELOG.md) for releases.

| ESPHome | State | Note |
| --- | --- | --- |
| 2026.12.0, 2026.12.1 | ✅ | `esphome compile test_device.yaml` and `test_device_esp8266.yaml` pass |
| Newer | 🧪 | Expected to build, not confirmed yet |
| Older than 2026.12.0 | ❌ | Not supported any more, update ESPHome |

ESPHome caches Git sources for one day. If you follow the default branch and want a fix at once, add `refresh: 0s` to the `external_components` entry for one build, or pin a release tag (`github://smazurov/esphome-ykh531e@v2.0.1`). After an upgrade check cool, off and fan, and that a cooling-only configuration does not offer heat.


## Development

```bash
uv sync                                       # install dependencies
uv run esphome compile test_device.yaml       # compile the test configuration
uv run --with pyright pyright                 # type check
sh tests/run.sh                               # test the encoder and decoder, needs only g++
```

Without a local g++, run the test in the ESPHome image:

```bash
docker run --rm --entrypoint sh -v "${PWD}:/src:ro" ghcr.io/esphome/esphome:2026.12.1 /src/tests/run.sh
```

The component lives in [`esphome/components/ykh531e`](esphome/components/ykh531e): `climate.py` is the ESPHome schema, `ykh531e.h` has the protocol constants, `ykh531e.cpp` the encoder and decoder.


## Contributing and reports

Your unit works, or it does not? Please tell us.

- [Open an issue](https://github.com/smazurov/esphome-ykh531e/issues) with your unit, your ESPHome version and the log, also when it worked. Heat mode reports are especially useful.
- Code and docs are welcome. Run `tests/run.sh` and compile `test_device.yaml` before you send a pull request and say what you tested on a real unit and what you did not.

> [!CAUTION]
> Please do not attach a `secrets.yaml` or logs with your Wi-Fi password to an issue.


## Credits

This project builds on the research of others: the [YK-H/531E reverse-engineering article by spans.fi](https://blog.spans.fi/2024/04/16/reverse-engineering-the-yk-h531e-ac-remote-control-ir-protocol.html), [crankyoldgit/IRremoteESP8266](https://github.com/crankyoldgit/IRremoteESP8266), [iverasp's ESPHome component](https://github.com/iverasp/esphome/tree/ykh531e), whose code and ideas this component is based on. Please visit and support them.


## License

Distributed under the ESPHome license: the C++ code under GPLv3, the Python code and everything else under MIT. See [LICENSE](LICENSE).
Frigidaire, ESPHome, Espressif and the other names used here belong to their owners.


<!-- MARKDOWN LINKS & IMAGES -->
[status-shield]: https://img.shields.io/badge/status-experimental-orange.svg?style=flat-square
[status-url]: #supported-devices
[issues-shield]: https://img.shields.io/github/issues/smazurov/esphome-ykh531e.svg?style=flat-square
[issues-url]: https://github.com/smazurov/esphome-ykh531e/issues
[license-shield]: https://img.shields.io/github/license/smazurov/esphome-ykh531e.svg?style=flat-square
[license-url]: https://github.com/smazurov/esphome-ykh531e/blob/main/LICENSE
