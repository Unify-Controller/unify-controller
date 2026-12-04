# Headband firmware

**Owners:** Huy (IMU, head-look, power), Isaac (MCU, wireless link) · **Prefix:** `hb_` · **Board:** Seeed XIAO ESP32-S3 + SparkFun BMI270 IMU (motion sensor) · **Status:** placeholder

The headband measures head movement and sends it to the dongle over ESP-NOW, where it becomes mouse movement (head-look).

## Current code

Huy's prototype lives in a separate repo, [HTr04/Senior-Design-Project](https://github.com/HTr04/Senior-Design-Project), on branch `feature/SDP-026-headband-stage1-tune`. It is an Arduino sketch with a Web Serial tuner, written for the LSM6DSV16X.

**Plan (decided 2026-12-03), in two steps:**

1. **Move it into this folder as a PlatformIO project**, still using the Arduino framework (`framework = arduino` in `platformio.ini`). It then builds the same way as the other devices, runs in CI, and can include the shared C headers in `firmware/components/`.
2. **Port it to native ESP-IDF** like the handset: follow [CONTRIBUTING section 4](../../docs/CONTRIBUTING.md#4-adding-a-new-device-project).

The sensor driver also changes from the LSM6DSV16X to the BMI270, matching the newer headband pod CAD.

Either way, the radio packet format must come from `firmware/components/unify_protocol/`, so all three devices agree on it.
