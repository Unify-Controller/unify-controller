# Unify Controller

[![CI](https://github.com/Unify-Controller/unify-controller/actions/workflows/ci.yml/badge.svg)](https://github.com/Unify-Controller/unify-controller/actions/workflows/ci.yml)

A head-tracking headband and a one-hand controller that let a player use one hand and head movement in PC games. Senior Design, University of California, Irvine. Advisor: Prof. Rainer Doemer.

**Target games:** Minecraft Bedrock (Windows) and Minecraft Java first; Valorant and Roblox second.

## System architecture

```
 Headband (XIAO ESP32-S3 + BMI270)      ──┐
                                          ├─ ESP-NOW 2.4 GHz ─▶ Dongle (XIAO ESP32-S3) ─ USB HID ─▶ Windows PC
 Handset (ESP32-S3 + stick + 14 buttons) ─┘                     merges inputs, owns game         sees a standard
                                                                profiles, link-loss failsafe     keyboard + mouse
```

Terms like ESP-NOW, USB HID and failsafe are explained in the [Glossary](docs/GLOSSARY.md).

Key decisions:
- **ESP-NOW to one USB dongle, not Bluetooth.** Each wearable sends to the dongle, so the PC needs no pairing or extra software, and one place merges inputs and releases keys if a link drops. Bluetooth (BLE HID) is a backup only. Prof. Doemer approved this design in November 2026 (exact date not recorded). The full decision records are ADR-015…ADR-019 in [HTr04/Senior-Design-Project](https://github.com/HTr04/Senior-Design-Project/blob/main/docs/DECISIONS.md).
- **Devices report physical state; the dongle owns meaning.** The handset sends "Index R pressed, stick at (x, y)". The dongle's active profile turns that into keys and mouse buttons. New games or new outputs (XInput, Nintendo Switch) are dongle-only changes.
- **Shared code lives in `firmware/components/`.** It is pure C with no hardware access, unit tested on a PC, and identical on every device.
- **Native ESP-IDF via PlatformIO.** No Arduino layer; versions are pinned in each `platformio.ini`. This includes the headband: its existing Arduino code is ported to ESP-IDF when it moves into this repo (see [firmware/headband](firmware/headband/README.md)).

## Repository layout

| Path | Contents | Owner |
|---|---|---|
| `firmware/components/unify_protocol` | What every device must agree on (button numbering, radio packets) | Team: tell affected owners before merging |
| `firmware/components/unify_input` | Debounce, stick math | Justin |
| `firmware/handset` | Handset firmware | Justin, Kirsten |
| `firmware/dongle` | Receiver dongle firmware | Kirsten (placeholder) |
| `firmware/headband` | Headband firmware | Huy, Isaac (placeholder) |
| `firmware/.clang-format`, `.clang-tidy` | Formatting and static-analysis rules | everyone |
| `docs/` | Style guide, contributing guide, design docs per device | everyone |

## Getting started

1. Install [VS Code](https://code.visualstudio.com/) and the **PlatformIO IDE** extension. The first build downloads ~1 GB of toolchain.
2. Clone the repo **into a path with no spaces** (e.g. `C:\dev\unify-controller`). ESP-IDF's build fails on paths containing spaces. Then open `unify.code-workspace` (File → Open Workspace from File).
3. Build, flash and monitor a device from its folder, e.g. the handset:

```powershell
cd firmware/handset
pio run -e handset -t upload
pio device monitor -e handset
pio test -e native
```

The last command runs the host unit tests and needs a host GCC; on Windows, install MSYS2 and add `C:\msys64\ucrt64\bin` to PATH.

## Documentation

- [Glossary](docs/GLOSSARY.md): plain-English meanings of the technical terms we use
- [Contributing](docs/CONTRIBUTING.md): ownership, git workflow, how to add files and devices
- [Code style guide](docs/STYLE_GUIDE.md): BARR-C (C) + C++ Core Guidelines (C++)
- [Handset firmware design](docs/handset/FIRMWARE_DESIGN.md)
- [Handset bring-up guide](docs/handset/BRINGUP_GUIDE.md)
- [Handset input viewer](firmware/handset/tools/input_viewer.html): live button/stick display in Chrome
