# Headband firmware

**Owners:** Huy (IMU, head-look, power), Isaac (MCU, wireless link) · **Prefix:** `hb_` · **Board:** Seeed XIAO ESP32-S3 + LSM6DSV16X IMU (motion sensor) · **Status:** placeholder

The headband measures head movement and sends it to the dongle over ESP-NOW, where it becomes mouse movement (head-look).

## Current code

Huy's prototype lives in a separate repo, [HTr04/Senior-Design-Project](https://github.com/HTr04/Senior-Design-Project), on branch `feature/SDP-026-headband-stage1-tune`. It is an Arduino sketch with a Web Serial tuner. When the team is ready to bring it into this repo, this folder is its home. Two options:

- **Keep it as Arduino:** move the sketch here as-is. It can still include the shared C headers in `firmware/components/` for the packet format.
- **Port it to ESP-IDF** like the handset: follow [CONTRIBUTING section 4](../../docs/CONTRIBUTING.md#4-adding-a-new-device-project).

Either way, the radio packet format must come from `firmware/components/unify_protocol/`, so all three devices agree on it.
