# Headband firmware

**Owners:** Huy (IMU, head-look, power), Isaac (MCU, wireless link) · **Prefix:** `hb_` · **Board:** Seeed XIAO ESP32-S3 + SparkFun BMI270 IMU (motion sensor) · **Status:** placeholder

The headband measures head movement and sends it to the dongle over ESP-NOW, where it becomes mouse movement (head-look).

## Current code

Huy's prototype lives in a separate repo, [HTr04/Senior-Design-Project](https://github.com/HTr04/Senior-Design-Project), on branch `feature/SDP-026-headband-stage1-tune`. It is an Arduino sketch with a Web Serial tuner, written for the LSM6DSV16X.

**Plan (decided 2026-12-03):** port it to **native ESP-IDF**, built with PlatformIO like the handset, as it moves into this folder. **Huy owns this port and will do it when he has time;** others should not change his code in the meantime. Follow [CONTRIBUTING section 4](../../docs/CONTRIBUTING.md#4-adding-a-new-device-project).

- **Carry over the head-look math.** Huy's `headlook_core.h` has no Arduino code in it, so it can move into `firmware/components/` with its host tests mostly unchanged.
- **Rewrite the hardware parts** (timer, I2C/SPI sensor reads, serial commands, saved settings) on ESP-IDF.
- **Switch the sensor driver** from the LSM6DSV16X to the BMI270, matching the newer headband pod CAD.
- **Keep the Web Serial tuner** working by printing the same serial lines and accepting the same `set name value` commands.

The radio packet format must come from `firmware/components/unify_protocol/`, so all three devices agree on it.
