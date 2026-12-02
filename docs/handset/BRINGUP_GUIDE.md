# Handset Bring-Up Guide (at home, no oscilloscope)

Goal: get the joystick and buttons working on the ESP32-S3-DevKitC-1U, checked through the serial monitor. Each step says **what to do**, **why**, and **what you should see**. Do the steps in order: each one adds only one new thing, so when something breaks, you know which change caused it.

New to a term? See the [Glossary](../GLOSSARY.md).

---

## 0. What you need

| Item | Notes |
|---|---|
| ESP32-S3-DevKitC-1U | |
| USB cable that carries **data** | Many phone-charging cables are power-only. If the PC doesn't detect the board, try another cable first. |
| Breadboard(s) + jumper wires | The DevKitC is wide. On one breadboard it covers all but one row of holes, so use **two breadboards side by side** with the board straddling the gap, or use female jumpers directly on the header pins. |
| Thumbstick | For now: the 5-pin joystick module from the Freenove kit (pins `GND +5V VRX VRY SW`), which needs no soldering. The Adafruit 512 breakout (needs soldering) wires up the same way and replaces it later. |
| 2–3 tactile buttons to start | You can add the rest once the first ones work. |
| Multimeter (optional) | Useful for continuity checks on the buttons. |

---

## 1. Know your board's two USB ports

The DevKitC has two USB-C ports, labeled on the board's printing (the silkscreen):

| Port | Connected to | We use it for |
|---|---|---|
| **UART** | A USB-to-serial converter chip, connected to the ESP32's serial port UART0 | Uploading (flashing) firmware and the serial monitor (**use this one now**) |
| **USB** | The ESP32-S3's own built-in USB hardware (GPIO19/20) | Later: the board will show up as a USB keyboard/mouse |

**Why:** keeping the serial monitor on the UART port means it keeps working later, when the other USB port becomes a keyboard and mouse (stage 2 in the [design doc](FIRMWARE_DESIGN.md#1-what-the-handset-does)).

**Check:** plug into **UART**, open Windows Device Manager → *Ports (COM & LPT)*. A new `COMx` port should appear (named "Silicon Labs CP210x" or "USB-SERIAL CH343", depending on board revision). If it shows a warning icon, install that chip's driver from the manufacturer.

---

## 2. Flash the firmware with nothing wired

**Do:** with **no wires connected**, flash and open the monitor (from `firmware/handset`):

```powershell
pio run -e handset -t upload
pio device monitor -e handset
```

(In VS Code you can use the PlatformIO toolbar: → Upload, then the plug icon for Monitor.)

**Then, with the monitor still open,** press the board's **RST** button. The board starts running as soon as the upload finishes, so the boot messages have usually scrolled past before the monitor connects. RST reboots it so you see them from the start. The monitor has to be open for this: the board only *sends* text over serial, and if nothing on the PC is listening, it's lost. **Don't** hold BOOT, which puts the board into download mode instead of running your program. Exit the monitor with `Ctrl+C` when you're done.

**Why first with nothing connected?** It tests the software and toolchain on their own. If this fails, the problem is not your wiring.

> **Before you start: switch to CSV output.** The handset normally prints readable lines like `Index L pressed`. This guide needs the raw numbers, so switch to the **CSV** format: run `pio run -t menuconfig`, go to *Unify handset* → *Telemetry format* → **CSV**, save, and upload again. Switch back when you're done. Both formats are explained in [design doc section 5](FIRMWARE_DESIGN.md#5-serial-monitor-output).

**You should see:**
1. `Unify handset ... (IDF v5.5.3 ...)`: the app started.
2. `15 buttons configured`: every pin passed validation.
3. Warnings about the stick moving or being noisy, and finally `rest measurement failed; using mid-scale fallback`. **This is expected:** with nothing connected, GPIO1/2 are *floating* (not connected to any voltage), so the ADC reads random values. The firmware detects that the reading isn't stable and refuses to treat it as a valid rest position. That's the safety check working.
4. A stream of `$IN,...` lines, 50 per second, with `buttons_hex` = `0000`. The chip's built-in pull-up resistors hold every unconnected button pin HIGH, which means "not pressed."
5. Once a second, a `$ST,...` line with the first number around **1000** (cycles per second) and the next three numbers **0**.

Reading a line: `$IN,<count>,<time_ms>,<buttons_hex>,<raw_x>,<raw_y>,<x>,<y>,<direction>`. Full format in [design doc section 5](FIRMWARE_DESIGN.md#5-serial-monitor-output).

---

## 3. Wire the thumbstick

**Unplug USB before wiring.** Changing wires on a powered board risks shorting a pin to a power rail.

**Mounting:** the module's 5 header pins are male. If they're straight, plug the module into a free area of the breadboard so each pin lands in its own 5-hole strip, then run jumpers from those strips to the DevKitC. If they're bent at a right angle, use female-to-male jumpers straight from the module pins to the breadboard instead. Either way, hold the module down when you push the stick so the contacts don't wiggle. A loose contact looks just like noise in step 4b.

| Module pin | (Adafruit 512 equivalent) | DevKitC pin | Why |
|---|---|---|---|
| **+5V** | VCC | **3V3** | **Ignore the "+5V" label. Connect it to 3V3, never 5V.** See below. |
| GND | GND | GND | Common ground: every voltage is measured against it. |
| VRX | Xout | **GPIO1** | ADC1 channel 0: reads the left/right voltage |
| VRY | Yout | **GPIO2** | ADC1 channel 1: reads the up/down voltage |
| SW | SEL | **GPIO3** | Stick click: a switch to GND when pressed |

Find pins by the labels printed next to them on the DevKitC, not by counting. GPIO1/2 and GPIO3 are on opposite headers.

**Why 3V3 even though the pin says +5V:** the module is just two potentiometers and a switch. It has no chip that needs 5 V, so it works at any supply voltage. The label only says what the module is usually powered from (5 V Arduino boards). Each pot's output swings all the way up to whatever you supply. At 5 V, a fully pushed stick would put about 5 V on GPIO1/2, which is above the ESP32-S3's roughly 3.6 V limit and could damage those pins. At 3V3 the output can't exceed 3.3 V. Many of these modules also have a pull-up resistor from SW to the same supply pin, which is another reason that pin must be 3V3.

**How it works:** each axis is a potentiometer (usually 10 kΩ) with its ends at 3.3 V and GND. The middle pin (the *wiper*) outputs a voltage between 0 and 3.3 V depending on stick position, about 1.65 V at rest. The ADC turns that into a number from 0 to 4095. This is called **ratiometric**: the output is always a *fraction of the supply voltage*, so the readings stay consistent even if the 3.3 V supply drifts a little.

**Expect a cheaper stick:** these modules often don't sit exactly at mid-scale at rest, may not reach the ends of the range, and are noisier than the Adafruit part. That's fine. The firmware measures the real rest point at boot, step 4a sets the travel limits from your measurements, and step 4b tells you whether the noise passes. Just keep in mind that results from this stick describe *this stick*, so redo 4a/4b once the Adafruit stick is installed.

**Why ADC1 and not ADC2:** on the ESP32-S3, ADC2 is shared with the Wi-Fi radio. Once the handset sends data over ESP-NOW (stage 3), ADC2 readings would fail whenever the radio transmits. ADC1 isn't affected.

---

## 4. Verify the stick

Plug USB back in, open the monitor, and **don't touch the stick for the first second** while it measures the rest position.

**You should see:** `stick rest X=~2000 Y=~2000 (measured)`, and in `$ST` the last field `stick_cal` = **1**.

Then check each direction. Watch `raw_x`, `raw_y` and the last field, the direction:

First decide which way is "forward." On the 5-pin module, the header pins usually point toward you or away from you; pick one and stick with it.

| Push stick | Expected direction | If wrong |
|---|---|---|
| Forward, but `raw_x` changes instead of `raw_y` | — | The axes are swapped for how you're holding it. Unplug USB and **swap the VRX and VRY wires** (GPIO1 ↔ GPIO2), then redo this table. |
| Forward (away from you) | `N` | If you get `S`, flip `BOARD_STICK_Y_INVERT` in `src/board.h` (`false` ↔ `true`) |
| Right | `E` | If you get `W`, flip `BOARD_STICK_X_INVERT` |
| Diagonal forward-right | `NE` | Fix the two above first |
| Slowly around a full circle | `E NE N NW W SW S SE` in order, no gaps or flicker | Note where it misbehaves |
| Partway (less than ~60%) | `-` (dead zone: small movements are ignored) | |

**Why invert flags instead of rewiring:** which way each axis points depends on how the stick is mounted in the controller. A setting in `board.h` is the one place that records "this is how our hardware is oriented." On Justin's test board, `BOARD_STICK_X_INVERT` is already `true` because left and right were mirrored.

### 4a. Measure the travel limits (replaces the placeholder values)

Push the stick fully **left**, **right**, **back** and **forward**, holding each for a second. Write down the smallest and largest `raw_x` and `raw_y` you see:

| | Min seen | Max seen |
|---|---|---|
| raw_x | | |
| raw_y | | |

Then set `BOARD_STICK_RAW_MIN` / `BOARD_STICK_RAW_MAX` in `board.h` to about **30 counts inside** what you measured (e.g. measured max 4095 → use 4065).

**Why inside the measurement:** if the limit equals the most extreme value you ever saw, a slightly worn or different stick might never reach "full," so full-scale output would become unreachable. Setting it a little inside guarantees every unit reaches full scale.

**Expect:** the maximum will probably sit at **4095** for a while near the end of travel. With the attenuation setting we use (12 dB, which lets the ADC measure up to about 3.1 V), anything above 3.1 V reads as the maximum, so the last ~6% of travel all reads 4095. That's fine for 8-direction (WASD) movement.

### 4b. Estimate noise without an oscilloscope

Capture 30 seconds of data with the stick untouched:

```powershell
pio device monitor -e handset -f log2file
```

This saves a `platformio-device-monitor-*.log` file in `firmware/handset`. Open it (or paste the `$IN` lines into a spreadsheet) and find the smallest and largest `raw_x` and `raw_y`.

**Pass:** peak-to-peak (largest minus smallest) **< 40 counts**, which is under 1% of full scale. That's the requirement in the handset specification.

**Why it matters:** noise near the dead-zone edge is what makes keys flicker. Knowing the *noise floor* (how much the reading wobbles on its own) tells you how much safety margin the 60%/50% on/off thresholds have.

---

## 5. Wire buttons, one at a time

**Unplug USB first.**

**Tactile switch pins:** the 4 legs are two pairs that are always connected inside. Pressing the button connects the two pairs. Easy rule: **use two diagonally opposite legs**, which are always on different sides of the switch. With a multimeter in continuity mode, you can confirm: no beep when released, beep when pressed.

**Wiring:** one leg to the GPIO, the diagonal leg to **GND**. **No resistor needed.**

**Why no resistor (active-low with a built-in pull-up):** the firmware turns on the ESP32's internal ~45 kΩ pull-up resistor on each button pin. Released, the pin is pulled up to 3.3 V and reads 1. Pressed, the switch connects it straight to GND and it reads 0. That's why the button is called **active-low**. The firmware flips the reading, so everywhere else in the code 1 means pressed. This needs fewer parts than an external resistor, and the pin can never short 3.3 V to GND.

Start with **Index R → GPIO4**. Press it and watch `buttons_hex`.

| Button | GPIO | `buttons_hex` when only it is pressed |
|---|---|---|
| Stick click | 3 | `0001` |
| Index R | 4 | `0002` |
| Index L | 5 | `0004` |
| Middle R | 6 | `0008` |
| Middle L | 7 | `0010` |
| Ring R | 8 | `0020` |
| Ring L | 9 | `0040` |
| Pinky R | 10 | `0080` |
| Pinky L | 11 | `0100` |
| D-pad Up | 12 | `0200` |
| D-pad Down | 13 | `0400` |
| D-pad Left | 14 | `0800` |
| D-pad Right | 21 | `1000` |
| Menu | 47 | `2000` |
| Clutch | 48 | `4000` |

**Why hex:** each button is one bit in a 16-bit number (bit *n* = button *n*). Hex shows 4 bits per digit, so you can read off which buttons are held. Two buttons together add up, e.g. Index R + Ring R = `0002 + 0020` = `0022`.

**Check for each button:**
1. Exactly **its** value appears, never another bit.
2. It goes back to `0000` on release.
3. Holding two buttons shows the sum.

**Without an oscilloscope:** tap a button as fast as you can 10–20 times. You can't measure bounce this way, but you're checking that it never sticks on or shows the wrong button. Measuring how long the contacts bounce (to tune the debounce time) waits until you're in the lab.

---

## 6. Boot-safety check

Hold any button (and push the stick) while pressing **RST**.

**Pass:** the board boots normally and the log appears.

**Why:** some ESP32-S3 pins ("strapping pins": GPIO0, 45, 46) are read at power-on to choose the boot mode. If a held button were wired to one of them, the board could boot into download mode and look dead. The pin map deliberately avoids them, and this test confirms that.

---

## 7. Record your results

Fill in the **Result** column of the [test checklist](FIRMWARE_DESIGN.md#6-bench-test-checklist-stage-1) with PASS / FAIL and the date, and note anything you changed in `board.h` and why. Test 7 (debounce delay, needs an oscilloscope) and possibly 6 (noise) stay **NOT RUN** until you have lab equipment. Writing NOT RUN honestly is better than leaving it blank or guessing.

Commit the `board.h` changes and results together, e.g. `handset: set stick travel limits and Y invert from bench measurement`.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| No COM port appears | Power-only cable, or plugged into the **USB** port | Swap cable; use the **UART** port |
| Upload fails "Failed to connect" | Board not in download mode | Hold **BOOT**, tap **RST**, release BOOT, retry upload |
| Build error "whitespace character in project paths" | ESP-IDF can't handle spaces in folder paths | Keep the repo in a path with no spaces, e.g. `C:\dev\unify-controller` |
| `stick_cal=0` with stick wired | Stick touched during boot, or VCC/GND not connected | Reboot without touching; check VCC is on **3V3** |
| Stick reads ~0 or ~4095 constantly | Xout/Yout wire on the wrong pin, or VCC missing | Check against the table in step 3 |
| Button always reads pressed | Wired across the same internal pair, or the leg is on GND twice | Use **diagonal** legs |
| Button never reads pressed | Not on GND, or wrong GPIO | Check the wire against the table in step 5 |
| `$ST` missed / timeouts not 0 | Firmware timing problem | Save the log (step 4b) and share it with the handset owner |
