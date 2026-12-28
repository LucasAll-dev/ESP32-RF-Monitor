<div align="center">

[Português](README.md) | **English**

<img src="docs/assets/banner.svg" width="100%" alt="ESP32-RF-Monitor: circuitos e ondas de rádio">

<h1>ESP32-RF-Monitor</h1>

**Experimental embedded RF, Wi-Fi and BLE observation platform**

An educational ESP32 platform for passive observation, embedded diagnostics and local administration.

<a href="https://www.espressif.com/en/products/socs/esp32"><img alt="ESP32" src="https://img.shields.io/badge/ESP32-target-009688"></a> <a href="https://github.com/espressif/esp-idf/tree/v5.4.5"><img alt="ESP-IDF 5.4.5" src="https://img.shields.io/badge/ESP--IDF-5.4.5-blue"></a> <a href="https://en.wikipedia.org/wiki/C_(programming_language)"><img alt="C" src="https://img.shields.io/badge/language-C-00599C"></a> <a href="https://www.freertos.org/"><img alt="FreeRTOS" src="https://img.shields.io/badge/RTOS-FreeRTOS-7B42BC"></a> <a href="https://www.sparkfun.com/datasheets/Components/SMD/nRF24L01Pluss_Preliminary_Product_Specification_v1_0.pdf"><img alt="nRF24L01" src="https://img.shields.io/badge/radio-nRF24L01-E4A11B"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/blob/main/LICENSE"><img alt="License" src="https://img.shields.io/github/license/LucasAll-dev/ESP32-RF-Monitor"></a>

<a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/actions/workflows/build.yml"><img alt="Build" src="https://github.com/LucasAll-dev/ESP32-RF-Monitor/actions/workflows/build.yml/badge.svg?branch=main"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/commits/main"><img alt="Last commit" src="https://img.shields.io/github/last-commit/LucasAll-dev/ESP32-RF-Monitor"></a>

<a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor"><img alt="Stars" src="https://img.shields.io/github/stars/LucasAll-dev/ESP32-RF-Monitor"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/forks"><img alt="Forks" src="https://img.shields.io/github/forks/LucasAll-dev/ESP32-RF-Monitor"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor/issues"><img alt="Issues" src="https://img.shields.io/github/issues/LucasAll-dev/ESP32-RF-Monitor"></a> <a href="https://github.com/LucasAll-dev/ESP32-RF-Monitor"><img alt="Size" src="https://img.shields.io/github/repo-size/LucasAll-dev/ESP32-RF-Monitor"></a>

<p><a href="#overview">Overview</a> · <a href="#features">Features</a> · <a href="#architecture">Architecture</a> · <a href="#hardware">Hardware</a> · <a href="#build">Build</a> · <a href="#validation">Validation</a> · <a href="#credits">Credits</a></p>

</div>

## Contents

- [Overview](#overview)
- [Goals and features](#features)
- [Interfaces and monitoring](#interfaces)
- [Persistent storage](#storage)
- [Architecture and technologies](#architecture)
- [Hardware and wiring](#hardware)
- [Installation and build](#build)
- [Physical recovery](#recovery)
- [Memory usage](#memory)
- [Tests and validation](#validation)
- [Repository layout](#repository)
- [Roadmap and limitations](#roadmap)
- [Security and contributions](#security)
- [Credits and Acknowledgments](#credits)
- [License and developer](#developer)

<a name="overview"></a>

## Overview

ESP32-RF-Monitor combines an ESP32, C firmware built with ESP-IDF and FreeRTOS,
an OLED, a potentiometer and buttons with an optional nRF24L01. Local web
administration and persistent storage complement the physical interface.

This experimental educational project supports authorized research. It
observes radio activity and diagnoses the system. RF sampling does not
identify signal sources or measure range.

<a name="features"></a>

## Goals and features

The goal is to combine passive observation, diagnostics and local controls
in extensible firmware. Use it only in authorized environments.

| Area | Feature | Status |
|---|---|---|
| Interface | SSD1306 OLED, BIOS, buttons and potentiometer | Implemented |
| Interface | SH1106 compile-time configuration | Implemented; physical validation pending |
| Wi-Fi | Periodic passive scans, network details and STA connection | Implemented |
| BLE | NimBLE passive scanning, bounded list and heuristic identification | Implemented |
| RF | nRF24L01 channel activity sampling | Implemented |
| RF | Fixed test packet between owned devices | Implemented; OLED confirmation |
| RF | Latest persisted aggregate summary | Partial; no time series |
| Administration | Authenticated local HTTP, modes and non-RF commands | Implemented |
| System | NVS, SPIFFS, heap, tasks, diagnostics and Safe Boot | Implemented |
| Validation | Long runs, full storage and power loss | Awaiting tests |
| Expansion | RF2, microSD and CC1101 | Planned |

RF mode is exclusive to the OLED. The web interface exposes no RF commands
or records.

<a name="interfaces"></a>

## Interfaces and monitoring

### OLED and controls

A 1024-byte framebuffer drives the 128 × 64 I²C OLED. The BIOS shows version,
CPU, heap and component states during boot. The potentiometer navigates
options. SELECT opens or confirms, BACK returns and ACTION runs the contextual
action. Toggle the BIOS under SETTINGS > DISPLAY.

| Mode | Behavior |
|---|---|
| OLED Only | Physical interface and monitoring; web server disabled |
| Web Only | Web administration; OLED drawing disabled |
| OLED + Web | Both interfaces available |

### Administrative web interface

In OLED + Web, open SETTINGS > WEB KEY and press ACTION. Join the
AP shown under SETTINGS > ACCESS POINT with the displayed key. Open `http://192.168.4.1` and enter
the same key in the token field. In production it changes at each boot and authenticates
the API via `X-Admin-Token`. HTTP runs on the local WPA2 network without TLS.
Do not expose the service to the internet.

In Web Only, the OLED does not display the new key after reboot. Restore
OLED + Web with SELECT + BACK at boot to obtain a visible key.

### Wi-Fi and BLE

Wi-Fi performs periodic passive scans using the ESP-IDF default dwell and
prevents overlapping scans. The web interface can request a STA connection
with operator-supplied credentials. mDNS/SSDP discovery and a gateway TCP
test are diagnostic actions. NimBLE runs passive scanning and keeps a bounded
device list. Advertisement identification is heuristic.

### Pentest Lab and diagnostics

The OLED **PENTEST LAB** menu provides mDNS/SSDP discovery, gateway-limited
TCP checks, Wi-Fi advertisement analysis, passive management-frame and PMF
counters, BLE scanning, and local reports. ACTION runs discovery and SELECT
opens its result list. The lab exposes no web routes and excludes offensive
modules from the reference project.

The 115200-baud serial output reports `diagnostics` every 30 seconds. In the
hardware capture, Wi-Fi found 9 APs in two successful scans and BLE observed
3 devices and 7 packets. The nRF24L01 failed RF_CH register readback and
remained unavailable. The physical cause needs verification. See
[Radio diagnostics](docs/RADIO_DIAGNOSTICS.md) and [Pentest Lab](docs/PENTEST_LAB.md).

### Local RF

The nRF24L01 samples relative activity per channel. In MONITORING > RF STATUS,
ACTION opens the latest saved summary, updated every five minutes.
SELECT opens confirmation for a fixed test packet between owned devices.
The packet has no cryptographic authentication. Arbitrary messages and web
access to RF are unavailable.

<a name="storage"></a>

## Persistent storage

SPIFFS mounts without automatic formatting. The raw partition is 0x170000 bytes
(1472 KiB). In testing of the source integrated version, ESP-IDF reported
**1,378,241 usable bytes**. Available space varies with files and garbage
collection.

The service uses a mutex, category quotas, batching and three rotating log
slots. SYSTEM > STORAGE shows total, used and available space. The first-run
test creates a diagnostic marker and a temporary file, checks write, read,
append and deletion, and checks the marker on the next boot. These tests
passed on the source version. Replacement writes are not power-loss
transactional. NVS preferences remain in the `monitor_ui` namespace.

<a name="architecture"></a>

## Architecture and technologies

The firmware uses C, ESP-IDF 5.4.5, FreeRTOS, NimBLE, TaskManager, HTTP,
SPIFFS, NVS and mDNS. The service worker processes commands and storage;
the monitoring task coordinates Wi-Fi scans and SPI radio access. The OLED
task uses I²C and reads GPIO/ADC controls. The server shares administrative
services and exposes no RF controls.

```mermaid
flowchart TD
  E["ESP32 / FreeRTOS"] --> T["TaskManager"]
  T --> U["OLED interface"]
  T --> S["Service worker"]
  T --> M["Monitoring task"]
  U --> I["I²C / OLED"]
  U --> G["GPIO / ADC"]
  U -->|"Local RF commands"| S
  W["Authenticated HTTP web"] -->|"Non-RF services"| S
  S --> N["NVS / SPIFFS"]
  S --> B["BLE / NimBLE"]
  M --> F["Passive Wi-Fi"]
  M --> R["SPI / nRF24L01"]
  S --> M
```

[Vector diagram](docs/assets/architecture.svg) · [Detailed architecture](docs/ARCHITECTURE.md)

<a name="hardware"></a>

## Hardware and wiring

**Required** ESP32 with 4 MiB flash, 128 × 64 I²C OLED, potentiometer and
three buttons. **Optional** nRF24L01 RF1 for RF observation and testing.
RF2 and microSD are reserved expansions without operational drivers.
CC1101 is a roadmap possibility.

![Pinout diagram](docs/assets/pinout.svg)

### Pin mapping

| Component | Function | GPIO |
|---|---|---|
| OLED | SDA | 21 |
| OLED | SCL | 22 |
| Potentiometer | ADC1 | 34 |
| SELECT | Input | 25 |
| BACK | Input | 26 |
| ACTION | Input | 27 |
| nRF24L01 RF1 | CE | 4 |
| nRF24L01 RF1 | CSN | 5 |
| SPI | SCK | 18 |
| SPI | MISO | 19 |
| SPI | MOSI | 23 |
| nRF24L01 RF2* | CE | 16 |
| nRF24L01 RF2* | CSN | 17 |
| microSD* | CS | 32 |

* Reserved expansion pins. Mapping follows `main/board.h`.

### Assembly

Use 3.3 V and a common GND. Supply the nRF24L01 with stable 3.3 V, never
directly from 5 V, and place decoupling near the module. Connect the
potentiometer wiper to GPIO 34 and its ends to 3.3 V and GND. Wire buttons
to GND; firmware enables their internal pull-ups. GPIO 34 is input-only
and has no internal pull-up. Check I²C pull-ups to 3.3 V and avoid external
resistors that change boot levels, especially on GPIO 5. Verify wiring
before powering the board.

<a name="build"></a>

## Installation and build

Requirements are Git, Python, CMake, Ninja, a system compiler and ESP-IDF
5.4.5. On Arch Linux, install the dependencies in the
[Espressif guide](https://docs.espressif.com/projects/esp-idf/en/v5.4.5/esp32/get-started/linux-macos-setup.html).
The IDF installer downloads the toolchain. The first build downloads
`espressif/mdns` 1.16.1 from the component registry.

### Arch Linux dependencies

Install host tools before running the IDF installer.

```bash
sudo pacman -S --needed git base-devel cmake ninja python python-pip flex bison gperf ccache dfu-util libusb fish
```

### Install

These commands install IDF if it is not already available.

```bash
git clone https://github.com/LucasAll-dev/ESP32-RF-Monitor.git
cd ESP32-RF-Monitor
git clone --recursive --branch v5.4.5 https://github.com/espressif/esp-idf.git ~/esp/esp-idf-v5.4.5
cd ~/esp/esp-idf-v5.4.5
./install.sh esp32
```


### Build with Fish

```fish
cd ~/Downloads/ESP32-RF-Monitor
source ~/esp/esp-idf-v5.4.5/export.fish
idf.py set-target esp32
idf.py build
idf.py size
```


Adjust the first `cd` if the repository is elsewhere. `scripts/dev.fish`
accepts `setup`, `build`, `size`, `flash`, `monitor` and `flash-monitor`,
with an optional serial port.

### Flash and monitor

Check the port and partition layout before flashing. The standard command
writes the bootloader, partition table and application. Back up important
data. Do not use erase-flash as an installation step.

```fish
idf.py -p /dev/ttyUSB0 -b 115200 flash monitor
```


Exit the monitor with Ctrl+]. See [BUILD](docs/BUILD.md) for selective
flashing. On Linux, check serial port permissions.

<a name="recovery"></a>

## Physical recovery

1. Hold SELECT and BACK together.
2. Press and release EN.
3. Wait for initialization.
4. Release SELECT and BACK.

This sequence restores OLED + Web in NVS. Holding SELECT + BACK + ACTION
at boot requests Safe Boot with radios off for that boot. SYSTEM > RECOVERY
also requests Safe Boot once. See [RECOVERY](docs/RECOVERY.md).

<a name="memory"></a>

## Memory usage

Measurements from the ESP-IDF 5.4.5 build of commit `9d7e1a9`, version 1.3.0.
These are static values and do not estimate runtime heap.

| Resource | Used | Limit | Usage |
|---|---:|---:|---:|
| Application binary | 1,210,480 B (0x127870) | 2,621,440 B | 46.18% |
| Static DRAM | 65,008 B | 124,580 B | 52.18% |
| IRAM | 114,906 B | 131,072 B | 87.67% |

Physical flash is 4 MiB. The application binary occupies 28.86% of that
total; the bootloader and other partitions also use flash. RAM limits
come from `idf.py size` and reflect build reservations.

<a name="validation"></a>

## Tests and validation

The local build and a clean-clone build passed with ESP-IDF 5.4.5.
The [ESP-IDF build](https://github.com/LucasAll-dev/ESP32-RF-Monitor/actions/workflows/build.yml)
workflow compiles and runs `idf.py size` on pushes to main, pull requests
and manual dispatch. The badge displays the result reported by GitHub.

The current application was flashed to the ESP32 and its hash verified.
Serial output confirmed Wi-Fi, BLE and SPIFFS initialization, including the
persistence test. The nRF24L01 failed SPI verification. Physical menu
navigation and recovery still require operator testing. Long-running rotation,
concurrency, full-flash and power-loss tests are also pending.
See [TESTS](docs/TESTS.md).

<a name="repository"></a>

## Repository layout

```text
main/                       Firmware and interfaces
components/monitor_support/  Wi-Fi, BLE, discovery and task support
docs/                       Guides and SVG diagrams
scripts/dev.fish            Development commands
.github/workflows/          CI build
CMakeLists.txt              ESP-IDF project
partitions.csv              Flash layout
sdkconfig.defaults          Default target configuration
dependencies.lock           Managed component versions
```

Real captures can be added under [screenshots](docs/assets/screenshots/README.md).
This version includes no device photographs.

<a name="roadmap"></a>

## Roadmap and limitations

- [x] OLED, BIOS and physical controls
- [x] Wi-Fi and BLE monitoring
- [ ] Validate the nRF24L01 on hardware
- [x] Administrative web, NVS and SPIFFS
- [x] Latest local RF summary on OLED
- [ ] Physically validate the current distribution and SH1106
- [ ] Implement RF2 and microSD
- [ ] Evaluate future CC1101 support
- [ ] Improve graphics and evaluate memory optimizations
- [ ] Expand automated and long-running tests
- [ ] Evaluate transactional protection against power loss

The web interface has no TLS. RF history stores only the latest summary,
and the test packet does not authenticate the peer. RF2, microSD and CC1101
are not operational.

<a name="security"></a>

## Security and contributions

Use only on authorized networks and devices. The web key is displayed on
the OLED, changes each boot and protects access on the local WPA2 network.
Never publish tokens, credentials, dumps or third-party data. Do not expose
the server to the internet. Follow local radio regulations.

Contributions should preserve pin assignments and persistent data. See
[CONTRIBUTING](CONTRIBUTING.md), [SECURITY](SECURITY.md) and [AGENTS](AGENTS.md).

<a name="credits"></a>

## Credits and Acknowledgments

ESP32-RF-Monitor was developed from components of
[ESP32WifiPhisher](https://github.com/Alexxdal/ESP32WifiPhisher), created and
maintained by its respective authors and contributors. The original MIT
notice identifies Alessandro D'Alterio.

This independent adaptation focuses on passive monitoring, embedded
diagnostics, RF experimentation and physical and administrative interfaces.
Original code remains credited to its respective authors. New implementations,
hardware adaptations, OLED integration, physical controls, storage and local
RF tools are developed by LucasAll-dev, as reflected in the history and
modified components. No affiliation, endorsement or partnership with the
original authors is claimed.

The project uses ESP-IDF (Apache-2.0), FreeRTOS (MIT), NimBLE (Apache-2.0),
cJSON (MIT), lwIP (BSD) and espressif/mdns (Apache-2.0). Dependencies retain
their own notices. See [NOTICE](NOTICE.md) for attribution and license links.
BLE identification uses heuristic references from Marauder, GhostESP and
Bluetooth SIG.

<a name="developer"></a>

## License and developer

Original code is distributed under the [MIT license](LICENSE), with its
copyright notice preserved. Dependencies follow their own licenses.

New implementations by [LucasAll-dev](https://github.com/LucasAll-dev).
