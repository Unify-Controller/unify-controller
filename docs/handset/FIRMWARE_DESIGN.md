# Handset Firmware Design

**Owner:** Justin Grino (handset buttons & joystick) · **Target:** ESP32-S3-DevKitC-1U-N8R8 · **Framework:** ESP-IDF 5.5 via PlatformIO · **Language:** C11

## 1. Scope

The handset reads 15 digital inputs (14 buttons + stick click) and a 2-axis analog thumbstick, and reports *physical* input state. It does **not** decide what any input means in a game. Keys, mouse buttons and profiles are assigned on the dongle (see the system decision record in the root README).

| Milestone | Deliverable | Status |
|---|---|---|
| M1 | 1 kHz sampling, debounce, stick calibration, console telemetry | Code complete; host tests pass; bench tests 3–4 PASS, others NOT RUN (§6) |
| M2 | USB HID keyboard + mouse on the DevKitC native USB port, Minecraft profile (standalone game test, poster "Gate 0") | Planned |
| M3 | ESP-NOW packet to the dongle, link-loss failsafe | Planned (with Kirsten) |

## 2. Source layout

```
firmware/
├── components/                 shared by every device, no hardware access
│   ├── unify_protocol/         inter-device contract (button bit positions; packets later)
│   └── unify_input/            debounce + stick math, unit tested on a PC
└── handset/
    ├── platformio.ini          pinned platform, envs: handset, native (tests)
    ├── sdkconfig.defaults      performance, watchdog and safety settings
    ├── src/
    │   ├── board.h              pin map and electrical constants
    │   ├── hs_buttons.[ch]      GPIO setup + one-shot snapshot of all buttons
    │   ├── hs_stick.[ch]        ADC1 one-shot driver with oversampling
    │   ├── hs_input_task.[ch]   1 kHz real-time task, publishes input snapshots
    │   ├── hs_telemetry.[ch]    console output for bench testing
    │   ├── Kconfig.projbuild    tunables in `menuconfig` > "Unify handset"
    │   └── main.c
    └── test/test_input/        Unity tests for components/unify_input
```

Rule: anything that can be pure logic goes in `components/` with no ESP-IDF includes, so it is unit tested on a laptop and reused unchanged by the dongle.

## 3. Pin map

Source: handset specification section 4.2. All buttons are active-low (GPIO → switch → GND) with the internal pull-up enabled.

| Input | GPIO | Bit (`unify_button_t`) |
|---|---|---|
| Stick X | 1 (ADC1_CH0) | analog |
| Stick Y | 2 (ADC1_CH1) | analog |
| Stick click | 3 | 0 |
| Index R / L | 4 / 5 | 1 / 2 |
| Middle R / L | 6 / 7 | 3 / 4 |
| Ring R / L | 8 / 9 | 5 / 6 |
| Pinky R / L | 10 / 11 | 7 / 8 |
| D-pad Up / Down / Left / Right | 12 / 13 / 14 / 21 | 9 / 10 / 11 / 12 |
| Menu | 47 | 13 |
| Clutch | 48 | 14 |

Constraints honored:
- **ADC1 only.** ADC2 is shared with the Wi-Fi/ESP-NOW radio and fails reads while it transmits.
- **No boot strapping pins** (GPIO0/45/46), so holding a button at power-on can't change the boot mode.
- **Reserved pins unused:** GPIO19/20 (native USB, needed for M2), GPIO43/44 (UART0 console), GPIO35–37 (octal PSRAM).
- **GPIO48 caveat:** on DevKitC-1 **v1.0** boards the RGB LED data line is GPIO48. The clutch still reads correctly, but the LED may flicker when it is pressed. Check the board revision.
- `hs_buttons_init()` rejects unassigned, duplicate or non-existent pins at boot.

## 4. Real-time pipeline

```
gptimer ISR (1 kHz, IRAM) ──notify──▶ input task (prio 23, core 1)
                                       1. snapshot GPIO_IN/IN1 registers
                                       2. debounce (shift register, 8 samples)
                                       3. ADC1 X,Y, 4x oversampled
                                       4. normalize → 8-way direction
                                       5. publish snapshot (spinlock)
                                       6. feed task watchdog
                                             │
                     hs_input_task_get_latest() ◀─┘── telemetry (prio 2, core 0)
                                                 later: USB HID / ESP-NOW
```

Design choices:
- **Hardware timer, not `vTaskDelay`.** The gptimer gives a jitter-free period. The ISR only sends a task notification, which keeps interrupt latency minimal and keeps all driver calls (ADC) in task context, where they are allowed.
- **Core 1.** Core 0 runs the Wi-Fi/ESP-NOW stack, so input timing is not disturbed by radio work in M3.
- **One register snapshot per cycle.** All buttons are sampled at the same instant, so chords such as jump + forward are never split across cycles.
- **Lock-protected snapshot.** Consumers get a consistent copy of all fields. The critical section is a ~40-byte struct copy.
- **Health counters.** Missed ticks, timer timeouts, ADC errors and worst-case cycle time are counted and reported once per second, so timing problems show up in telemetry and don't fail silently.

### 4.1 Debounce

Each input shifts its sample into an 8-bit history. State changes only when the last *N* samples all agree (N = `CONFIG_UNIFY_DEBOUNCE_WINDOW`, default 8).

- **Latency:** exactly N ms at 1 kHz (spec acceptance: ≤ 8 ms).
- **Rejection:** any bounce burst shorter than N ms.
- **Trade-off:** lowering N to 4–5 halves input latency. The 12 mm tactiles typically bounce for under 5 ms; measure on the scope before lowering it.

### 4.2 Thumbstick

1. **Sampling.** ADC1 one-shot, 12 dB attenuation, 12-bit, averaging N back-to-back conversions (default 4). Averaging conversions within one cycle lowers noise without the lag a low-pass filter would add.
2. **Rest calibration at boot.** 64 samples are taken while the stick is untouched. If the spread exceeds 80 counts (~2 %), the stick moved, so the measurement is retried up to 5 times. After that, the firmware falls back to mid-scale and reports `stick_cal=0`.
3. **Normalization.** Piecewise linear on each side of the rest point, giving ±32767 with +X = right and +Y = forward. A stick that rests off-center still reaches full scale both ways. An invalid calibration outputs 0, so the result is "no movement", never a stuck key.
4. **8-way quantization.** Entry at 60 % radius, release at 50 % (radial hysteresis). The current sector is held until the angle passes the 22.5° boundary by 4° (angular hysteresis). Without hysteresis, a stick resting on a boundary would rapidly toggle W ↔ W+D.

**Known limit:** at 12 dB attenuation the S3 ADC saturates near 3.1 V, so the top ~6 % of each axis's travel reads as full scale. This doesn't matter for digital WASD; for analog output (Roblox / gamepad), measure real travel limits and store them per device.

**Not yet implemented** (spec §5.2 step 4): counter-strafe pulse injection. That is a game-output behavior, so it belongs to the dongle profile layer, not the handset.

## 5. Telemetry format

Console on the DevKitC **UART** port, 115200 baud. Two formats, selected by `UNIFY_TELEMETRY_FORMAT` in menuconfig.

**Readable (default).** One line per change, nothing while inputs are steady. A health warning is printed only when the counters are non-zero.

```
Ready. Press buttons or move the stick.
Index L pressed
Pinky R pressed
Index L released
Stick Up-Right
Stick centered
```

Stick directions are Up/Down/Left/Right and the four diagonals, from the 8-way quantizer (Up = forward). Polling runs at `UNIFY_TELEMETRY_RATE_HZ`, so a tap shorter than one period (20 ms at 50 Hz) can be missed.

**CSV.** Stable and machine-parseable, for logging and the numeric checks in §6:

```
$IN,<seq>,<t_ms>,<buttons_hex>,<raw_x>,<raw_y>,<x>,<y>,<dir>     at 50 Hz
$ST,<cycles>,<missed>,<timeouts>,<adc_err>,<cycle_max_us>,<stick_cal>   at 1 Hz
```

Example: `$IN,51234,51234,0022,2051,3990,0,32767,N` means Index R + Ring R held and the stick pushed fully forward.

**Input viewer.** [`firmware/handset/tools/input_viewer.html`](../../firmware/handset/tools/input_viewer.html) shows the inputs as a picture: button boxes light up when pressed, and a 3×3 grid shows the stick direction. Close `pio device monitor` first (only one program can use the COM port), open the file in Chrome or Edge, click **Connect** and pick the board's port. It reads either telemetry format, so no menuconfig change is needed.

Healthy `$ST`: `cycles` ≈ 1000 per second, `missed = timeouts = adc_err = 0`, `cycle_max_us` well under 1000, `stick_cal = 1`.

## 6. Bench bring-up checklist (M1)

| # | Test | Pass criterion | Result |
|---|---|---|---|
| 1 | Boot log | No errors; `stick rest X=… Y=… (measured)` | NOT RUN |
| 2 | `$ST` at idle | 1000 cycles/s, 0 missed/timeouts/adc_err | NOT RUN |
| 3 | Press each button | Exactly its bit sets in `$IN`, none other | PASS (2026-12-01) |
| 4 | Stick directions | Forward → `N`, right → `E`; else flip `BOARD_STICK_*_INVERT` | PASS (2026-12-01) after setting `BOARD_STICK_X_INVERT = true`: left/right were mirrored on this board |
| 5 | 360° stick sweep | All 8 sectors appear in order, no gaps or flicker | NOT RUN |
| 6 | ADC noise | Stick at rest: raw X/Y peak-to-peak < 40 counts | NOT RUN |
| 7 | Debounce latency | Scope switch contact vs. bit change ≤ 8 ms | NOT RUN |
| 8 | Hold button at power-on | Board still boots normally | NOT RUN |

## 7. Tunables (`pio run -t menuconfig` → Unify handset)

| Option | Default | Effect |
|---|---|---|
| `UNIFY_INPUT_RATE_HZ` | 1000 | Sample rate of the whole pipeline |
| `UNIFY_DEBOUNCE_WINDOW` | 8 | Debounce samples (= ms of added latency at 1 kHz) |
| `UNIFY_ADC_OVERSAMPLE` | 4 | ADC conversions averaged per axis per cycle |
| `UNIFY_STICK_CENTER_SAMPLES` | 64 | Samples for boot rest measurement |
| `UNIFY_STICK_CENTER_MAX_SPREAD` | 80 | Allowed noise during rest measurement |
| `UNIFY_TELEMETRY_ENABLE` / `_RATE_HZ` | y / 50 | Console stream |
| `UNIFY_TELEMETRY_FORMAT` | Readable | Readable event lines, or the `$IN`/`$ST` CSV stream |

Runtime tuning over serial (`set name value`, matching Huy's headband tuner) is planned with M2.
