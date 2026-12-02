# Dongle firmware

**Owner:** Kirsten · **Prefix:** `dg_` · **Board:** Seeed XIAO ESP32-S3 · **Status:** not started

The dongle plugs into the PC over USB. It:
- receives ESP-NOW packets from the handset and headband;
- merges them and applies the active game profile;
- appears to Windows as a standard USB keyboard and mouse.

It is the only device that knows what a button *means* in a game.

## Getting started

Follow [CONTRIBUTING section 4: Adding a new device project](../../docs/CONTRIBUTING.md#4-adding-a-new-device-project). In short: copy the handset project skeleton, rename it to `dongle`, and write `src/board.h`.

## Shared code you can use now

- `unify/handset_buttons.h`: the bit number of every handset button. Every device must agree on it.
- `unify/stick.h`: stick math, including `unify_dir8_to_wasd()` for turning a stick direction into WASD keys.

Both live in [`firmware/components/`](../components/) and are pulled in automatically by the project `CMakeLists.txt`.
