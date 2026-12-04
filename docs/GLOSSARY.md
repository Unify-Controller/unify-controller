# Glossary

Plain-English meanings of the technical words used in this repo. If you use a term in a doc or comment that isn't here and a teammate might not know it, add it.

| Term | Meaning |
|---|---|
| **Active-low** | A button wired so that *pressed* reads as 0 (low voltage) and *released* reads as 1. Our buttons connect the pin to ground when pressed. |
| **ADC** (analog-to-digital converter) | The part of the chip that turns a voltage into a number. The ESP32-S3's ADC turns 0–3.3 V into 0–4095. We use it to read the joystick. The chip has two, ADC1 and ADC2; we only use ADC1, because ADC2 stops working while the radio is transmitting. |
| **Attenuation (ADC)** | An ADC setting that chooses its input voltage range. At the 12 dB setting we use, the ESP32-S3 measures about 0–3.1 V. |
| **Bit / bitmask** | A number where each binary digit (bit) means one yes/no thing. We store all 15 buttons in one 16-bit number: bit 0 is the stick click, bit 1 is Index R, and so on. A 1 means pressed. |
| **Calibration (stick)** | Measuring where the joystick sits when nobody touches it, so that position can count as "centered." The handset does this at power-on. |
| **CI** (continuous integration) | GitHub automatically building and testing the code on every pull request, so problems are caught before they reach `main`. See [CONTRIBUTING section 5](CONTRIBUTING.md#5-automatic-checks-ci). |
| **Core** | The ESP32-S3 has two processors (cores 0 and 1) that run at the same time. The radio uses core 0, so time-critical input code runs on core 1. |
| **Critical section** | A few lines of code that only one task can run at a time. We use one so no task ever reads the input data while another task is halfway through updating it. |
| **CSV** | "Comma-separated values": a line of numbers separated by commas, easy for a script or spreadsheet to read. One of the handset's two output formats. |
| **Dead zone** | The area around the stick's center where small movements are ignored, so a resting thumb doesn't press any keys. |
| **Debounce** | A mechanical button's contacts bounce for a few milliseconds when pressed or released, so it flickers on and off. Debouncing waits until the reading has been steady for a while (8 ms by default) before accepting a change. |
| **Dongle** | Our small USB stick that plugs into the PC. It receives data from the handset and headband by radio, and acts as a keyboard and mouse. |
| **ESP-IDF** | Espressif's official software toolkit for programming ESP32 chips. We use it instead of Arduino. |
| **ESP-NOW** | A simple, low-latency radio protocol built into ESP32 chips. It's how the handset and headband talk to the dongle. |
| **Failsafe** | What a device does when something goes wrong, e.g. the radio link drops. Ours always releases every key and centers the stick, so the player never gets a stuck key. |
| **Firmware** | The program that runs on a microcontroller. |
| **FreeRTOS / task** | FreeRTOS is the small operating system ESP-IDF includes. It runs several *tasks* (independent loops) at once, each with a priority. The handset has an input task (high priority) and a printing task (low priority). |
| **GPIO** | "General-purpose input/output": one of the chip's numbered pins. "GPIO4" means pin number 4. |
| **Handset** | The one-hand controller with the buttons and joystick. |
| **Headband** | The head-worn device with a motion sensor (IMU) that turns head movement into mouse movement. |
| **HID** (USB HID) | "Human Interface Device": the standard USB type for keyboards, mice and game controllers. Any PC accepts a HID device without installing a driver. |
| **Hysteresis** | Using two different thresholds to turn something on and off, so a value sitting right at the edge doesn't flicker. Example: a stick direction turns on at 60% of full push but only turns off below 50%. |
| **IMU** | "Inertial measurement unit": a motion sensor (accelerometer + gyroscope). The headband's is a BMI270 (SparkFun breakout). |
| **Interrupt / ISR** | An *interrupt* makes the processor stop what it's doing and immediately run a short function, the *interrupt service routine* (ISR). Our timer triggers one 1000 times a second. |
| **IRAM** | Fast internal memory. Code that must run even while the flash memory is busy, like an ISR, has to be stored there. |
| **Kconfig / menuconfig** | ESP-IDF's settings system. `pio run -t menuconfig` opens a text menu where you change settings (like the sample rate) without editing code. |
| **Latency** | Delay. "Input latency" is the time from pressing a button to the PC seeing it. |
| **Normalize** | Convert a raw reading into a standard range. We turn the stick's raw 0–4095 into −32767 to +32767, with 0 at center. |
| **Oversampling** | Taking several readings in a row and averaging them, which reduces random noise. |
| **PlatformIO** | The VS Code extension we use to build, upload and test firmware. Commands start with `pio`. |
| **Potentiometer (pot)** | A knob-like resistor whose output voltage changes as it turns. Each joystick axis is one. |
| **Profile** | A per-game mapping on the dongle, e.g. "in Minecraft, Index R = left click." The handset itself doesn't know about games. |
| **Pull-up resistor** | A resistor that holds a pin at 3.3 V (reads 1) when nothing else is connected. The ESP32-S3 has built-in ones we turn on for each button. |
| **Quantization (8-way)** | Rounding a smooth value to a few fixed choices. We round the stick's exact position to one of 8 directions (or centered). |
| **Serial monitor / COM port** | The text console the board prints to over USB. `pio device monitor` opens it. Only one program can use the COM port at a time. |
| **Shift register (debounce)** | A row of bits where each new bit pushes in at one end and the oldest falls off the other. Our debouncer keeps each button's last 8 readings this way. |
| **Spinlock** | The kind of lock behind our critical sections. A task waiting for it keeps checking ("spins") until it's free, which is fast when the lock is only held for a moment. |
| **Strapping pin** | A pin the chip reads at power-on to decide how to boot (GPIO0, 45 and 46 on the ESP32-S3). We keep buttons off them, so holding a button at power-on can't stop the board from starting. |
| **Task notification** | A FreeRTOS signal one task (or an interrupt) sends to wake another task. Lighter and faster than a queue when no data needs to be passed. |
| **Telemetry** | In this repo: the text the handset prints on the serial monitor so we can see what it's doing. |
| **Unit test** | A small automated check that one piece of code gives the right answer. Ours run on a PC with `pio test -e native`. |
| **Watchdog** | A timer that restarts the chip if the program freezes. The input task "feeds" it every cycle to prove it's still running. |
