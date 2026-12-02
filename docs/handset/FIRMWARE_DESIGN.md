# Handset Firmware Design

**Owner:** Justin Grino (handset buttons and joystick) · **Board:** ESP32-S3-DevKitC-1U-N8R8 · **Tools:** ESP-IDF 5.5 through PlatformIO, C11

New to a term? See the [Glossary](../GLOSSARY.md).

## 1. What the handset does

The handset reads its 15 buttons (14 buttons plus pressing the joystick down) and its joystick, and reports **what is physically pressed**: "Index R is down, stick is pushed up-right."

It does **not** decide what a button does in a game. The dongle turns button presses into keys and mouse clicks using a per-game profile. That way, supporting a new game only means changing the dongle.

| Stage | What it adds | Status |
|---|---|---|
| **1. Read the inputs** | Read every button and the joystick 1000 times a second, debounce the buttons, print the results for testing | Done. Unit tests pass. Bench tests 3 and 4 pass; the rest aren't run yet (see section 6). |
| **2. Act as a USB keyboard and mouse** | Plug the handset straight into a PC and play Minecraft with it, no dongle needed. This proves the controls work before the radio exists. | Planned |
| **3. Send to the dongle by radio** | Send the inputs over ESP-NOW; release every key if the radio link drops | Planned (with Kirsten) |

## 2. Files

```
firmware/
├── components/                 shared by every device; pure logic, no hardware access
│   ├── unify_protocol/         what every device agrees on (button numbering; radio packets later)
│   └── unify_input/            debounce and joystick math, unit tested on a PC
└── handset/
    ├── platformio.ini          build settings (board, tool versions, test setup)
    ├── sdkconfig.defaults      ESP-IDF settings we changed from the defaults
    ├── src/
    │   ├── board.h              which pin each button and the stick use
    │   ├── hs_buttons.[ch]      set up the button pins and read all of them at once
    │   ├── hs_stick.[ch]        read the joystick's two axes with the ADC
    │   ├── hs_input_task.[ch]   the 1000-times-a-second loop that ties it all together
    │   ├── hs_telemetry.[ch]    prints the inputs on the serial monitor for testing
    │   ├── Kconfig.projbuild    adjustable settings (shown in menuconfig)
    │   └── main.c               starts everything
    ├── test/test_input/        unit tests for components/unify_input
    └── tools/input_viewer.html  web page that shows button presses live
```

**Rule:** anything that is pure logic (math, decisions) goes in `components/`, with no hardware code. That way it can be tested on a laptop, and the dongle can reuse it unchanged.

## 3. Pin map

From the handset specification (section 4.2). Every button connects its pin to ground (GND) when pressed, and the chip's built-in pull-up resistor holds the pin high when released. So 0 means pressed ("active-low").

| Input | GPIO pin | Bit number |
|---|---|---|
| Stick left/right (X) | 1 | (analog) |
| Stick up/down (Y) | 2 | (analog) |
| Stick click | 3 | 0 |
| Index R / L | 4 / 5 | 1 / 2 |
| Middle R / L | 6 / 7 | 3 / 4 |
| Ring R / L | 8 / 9 | 5 / 6 |
| Pinky R / L | 10 / 11 | 7 / 8 |
| D-pad Up / Down / Left / Right | 12 / 13 / 14 / 21 | 9 / 10 / 11 / 12 |
| Menu | 47 | 13 |
| Clutch | 48 | 14 |

Why these pins:
- **The stick uses ADC1 (pins 1 and 2).** The chip's other ADC, ADC2, stops working whenever the radio transmits.
- **No buttons on strapping pins (0, 45, 46).** The chip checks these at power-on to decide how to boot, so a held button could stop it from starting.
- **Pins left free on purpose:**
  - 19 and 20: the USB port that stage 2 needs;
  - 43 and 44: the serial monitor;
  - 35–37: used internally by the board's extra memory.
- **Pin 48 on older boards:** on version 1.0 DevKitC boards, pin 48 also drives the on-board RGB LED. The Clutch button still works, but the LED may flicker when you press it.
- **Checked at boot:** `hs_buttons_init()` refuses to start if two buttons share a pin or a pin is missing.

## 4. How the input loop works

```
hardware timer (1000x per second)
      │  interrupt: "time for the next reading"
      ▼
input task (high priority, core 1)          every 1 ms:
   1. read all 15 button pins at once
   2. debounce: accept a change only after it's been steady for 8 ms
   3. read the stick's X and Y (each averaged over 4 readings)
   4. convert the stick to a direction (Up, Up-Right, ..., or centered)
   5. save a copy of everything for other tasks to read
   6. tell the watchdog "still running"
      │
      ▼
hs_input_task_get_latest()  ◀──  printing task (low priority, core 0)
                                 later: USB keyboard/mouse, radio
```

Why it's built this way:
- **A hardware timer starts each cycle.** A timer interrupt fires every 1 ms, exactly on time. Its interrupt function (ISR) only sends the input task a *task notification* (a lightweight "wake up" signal); the task does the real work. ISRs must be tiny, and the ADC isn't allowed to be used from inside one. The ISR is stored in IRAM (fast internal memory) so it keeps running even while flash memory is busy.
- **The input task runs on core 1.** The radio uses core 0, so radio activity in stage 3 won't delay input reading.
- **All buttons are read in a single step:** one read of the chip's GPIO input registers, the hardware memory locations that hold every pin's current level. So two buttons pressed together, like jump + forward, always show up in the same cycle.
- **Shared data is protected.** Other tasks get a copy through `hs_input_task_get_latest()`. A critical section (a spinlock: a lock that both cores respect) makes sure they never read it half-updated.
- **Health counters.** The loop counts missed cycles, ADC errors, and the longest a cycle took. The printing task reports problems, so timing bugs show up instead of hiding.

### 4.1 Debounce

Each button keeps a history of its last 8 readings, one per millisecond, stored as the 8 bits of a byte. Each new reading shifts in and the oldest falls off, which is why this is called a *shift-register debouncer*. A press or release is accepted only when all 8 agree.

- **Delay added:** exactly 8 ms. The specification allows up to 8 ms.
- **What it filters out:** any contact bounce shorter than 8 ms.
- **Trade-off:** 4–5 readings would halve the delay. Our 12 mm buttons usually bounce for under 5 ms, but measure them on an oscilloscope before lowering it. The setting is `UNIFY_DEBOUNCE_WINDOW` (section 7).

### 4.2 Joystick

1. **Reading.** Each axis is a potentiometer whose voltage the ADC converts to a 12-bit number, 0–4095. Every cycle, the firmware takes 4 readings in a row and averages them (*oversampling*). This reduces noise without the delay a smoothing filter would add.
2. **Finding center at power-on.** The firmware takes 64 readings while the stick is untouched.
   - If they vary by more than 80 (about 2%), someone was touching the stick, so it tries again, up to 5 times.
   - If every attempt fails, it assumes the middle of the range (2048) and reports that calibration failed.
3. **Scaling (normalization).** Raw readings become −32767 to +32767, with 0 at center, + = right and + = up.
   - Each side of center is scaled separately (*piecewise linear*), so a stick that rests slightly off-center still reaches full scale in both directions.
   - If the calibration is invalid, the output stays at 0 ("not moving"), never a stuck direction.
4. **Direction (8-way quantization).** The stick position is rounded to the nearest of 8 directions, or "centered."
   - A direction turns **on** at 60% of full push and **off** below 50%.
   - The current direction is kept until the stick moves 4° past the boundary into the next one.
   - Using different on/off points like this is called hysteresis. Without it, a stick resting exactly on a boundary would flicker between, say, W and W+D.

**Known limit:** with the ADC's 12 dB attenuation setting (which sets its input range), the ESP32-S3 can't measure above about 3.1 V, so the last ~6% of the stick's travel all reads as maximum. That doesn't matter for 8-direction (WASD) movement. For smooth analog movement later (Roblox, gamepad mode), measure each stick's real limits.

**Not done here:** "counter-strafe" (briefly pressing the opposite key when you let go, to stop faster in Valorant). That's game-specific behavior, so it belongs in the dongle's profiles.

## 5. Serial monitor output

The handset prints on the board's **UART** USB port at 115200 baud. There are two formats; choose one in menuconfig under *Telemetry format*.

**Readable (default).** One line each time something changes, and nothing while you hold still. A warning appears only if the input loop has a problem.

```
Ready. Press buttons or move the stick.
Index L pressed
Pinky R pressed
Index L released
Stick Up-Right
Stick centered
```

The printing task checks for changes 50 times a second, so a tap shorter than 20 ms might not be printed. Normal presses are much longer.

**CSV.** Every value, as comma-separated numbers, for scripts and the measured checks in section 6:

```
$IN,<count>,<time_ms>,<buttons_hex>,<raw_x>,<raw_y>,<x>,<y>,<direction>       50 times a second
$ST,<cycles>,<missed>,<timeouts>,<adc_errors>,<longest_cycle_us>,<stick_calibrated>   once a second
```

How to read them:
- **`$IN` example:** `$IN,51234,51234,0022,2051,3990,0,32767,N` means Index R and Ring R are held (`0022` = bit 1 + bit 5) and the stick is pushed fully up.
- **Healthy `$ST`:** about 1000 cycles a second; missed, timeouts and ADC errors all 0; longest cycle well under 1000 µs; stick_calibrated = 1.

**Input viewer.** [`tools/input_viewer.html`](../../firmware/handset/tools/input_viewer.html) shows the inputs as a picture: button boxes light up when pressed, and a compass grid shows the stick direction. To use it:
1. Close the serial monitor first, since only one program can use the port.
2. Open the page in Chrome or Edge.
3. Click **Connect** and pick the board's port.

It works with either format.

## 6. Bench test checklist (stage 1)

How to run each test: [Bring-up guide](BRINGUP_GUIDE.md).

| # | Test | Passes when | Result |
|---|---|---|---|
| 1 | Startup messages | No errors, and `stick rest X=… Y=… (measured)` | NOT RUN |
| 2 | Health with nothing pressed | `$ST`: ~1000 cycles/s, 0 missed, 0 timeouts, 0 ADC errors | NOT RUN |
| 3 | Press each button | Only that button shows as pressed | PASS (2026-12-01) |
| 4 | Stick directions | Up shows `N`, right shows `E` | PASS (2026-12-01): left/right were mirrored on this board, fixed by setting `BOARD_STICK_X_INVERT` to `true` in `board.h` |
| 5 | Slow full circle with the stick | All 8 directions appear in order, with no gaps or flicker | NOT RUN |
| 6 | Stick noise | Untouched, raw X and Y each vary by less than 40 | NOT RUN |
| 7 | Debounce delay | On an oscilloscope: button contact to accepted press ≤ 8 ms | NOT RUN (needs lab oscilloscope) |
| 8 | Button held at power-on | Board still starts normally | NOT RUN |

## 7. Adjustable settings

Open with `pio run -t menuconfig` → *Unify handset*.

| Setting | Default | What it does |
|---|---|---|
| `UNIFY_INPUT_RATE_HZ` | 1000 | How many times a second inputs are read |
| `UNIFY_DEBOUNCE_WINDOW` | 8 | Steady readings needed to accept a press or release (= ms of delay at 1000 Hz) |
| `UNIFY_ADC_OVERSAMPLE` | 4 | Stick readings averaged per axis, per cycle |
| `UNIFY_STICK_CENTER_SAMPLES` | 64 | Readings used to find center at power-on |
| `UNIFY_STICK_CENTER_MAX_SPREAD` | 80 | How much those readings may vary before calibration retries |
| `UNIFY_TELEMETRY_ENABLE` | on | Print inputs on the serial monitor |
| `UNIFY_TELEMETRY_RATE_HZ` | 50 | How often the printing task checks inputs |
| `UNIFY_TELEMETRY_FORMAT` | Readable | Readable lines, or CSV |

**Planned:** changing settings while the handset runs, by typing commands like `set debounce 5` on the serial monitor. This matches how Huy's headband tuner works.
