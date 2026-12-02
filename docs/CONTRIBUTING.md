# Contributing

How we work together in this repo. For how the code itself should look, see the [Code Style Guide](STYLE_GUIDE.md). For technical terms, see the [Glossary](GLOSSARY.md).

## 1. Who owns what

Everyone works in their own device folder. Before merging a change to shared code, give the people it affects a heads-up.

| Folder | Owner | Prefix |
|---|---|---|
| `firmware/handset/` | Justin (Kirsten for the radio link) | `hs_` |
| `firmware/dongle/` | Kirsten | `dg_` |
| `firmware/headband/` | Huy, Isaac | `hb_` |
| `firmware/components/unify_input/` | Justin | `unify_` |
| `firmware/components/unify_protocol/` | **whole team**: get an OK from every affected device owner first | `unify_` |
| `docs/<device>/` | that device's owner | |

## 2. Git workflow

1. **Never commit to `main` directly.** Create a branch named `<name>/<topic>`, e.g. `justin/handset-usb-hid`.
2. **One change per branch.** Open a pull request early, marked *draft* while you're still working.
3. **Before merging,** go through the checklist in [Style Guide section 11](STYLE_GUIDE.md#11-before-you-open-a-pull-request).
4. **Merge it yourself once CI is green.** No approval is required, so nobody gets blocked waiting. Reviews are still welcome: if you want a second pair of eyes, add a teammate as a reviewer.
5. **Exception: shared protocol changes.** Before merging a change to `firmware/components/unify_protocol/`, get an OK from every device owner it affects (a comment on the pull request is enough). That code defines what goes over the radio, so a surprise change can break someone else's device.

**Commit messages:** `<area>: <what you did, imperative>`. For example:
- `handset: add angular hysteresis to 8-way stick`
- `dongle: parse handset packet v1`
- `docs: record bring-up test 5 result`

## 3. Adding a file to an existing device

1. Create the pair `src/<prefix>_<name>.h` and `src/<prefix>_<name>.c`, e.g. `hs_haptics.h` / `hs_haptics.c`.
2. Start each file from the templates below.
3. Add the `.c` to `SRCS` in `src/CMakeLists.txt`.
4. If it needs another ESP-IDF component (e.g. `esp_driver_ledc`), add that to `REQUIRES` in the same file.
5. If the code is pure logic with no hardware access, put it in `firmware/components/` instead and add unit tests.

**Header template** (`hs_example.h`):

```c
/**
 * @file hs_example.h
 * @brief One sentence: what this module does.
 *
 * Anything a caller must know: which task may call it, timing, units.
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief What the function does.
 *
 * @param rate_hz  What the parameter means, with its unit.
 * @return ESP_OK on success, or which errors and why.
 */
esp_err_t hs_example_start(uint32_t rate_hz);

#ifdef __cplusplus
}
#endif
```

**Source template** (`hs_example.c`):

```c
/**
 * @file hs_example.c
 * @brief Implementation of hs_example.h.
 */
#include "hs_example.h"

#include "esp_log.h"

static const char *TAG = "hs_example";

/** Short description of this private helper. */
static void helper(void)
{
}

esp_err_t hs_example_start(uint32_t rate_hz)
{
    ESP_LOGI(TAG, "starting at %u Hz", (unsigned)rate_hz);
    helper();
    return ESP_OK;
}
```

## 4. Adding a new device project

The dongle and headband folders are placeholders until their owners start them. To set one up:

1. Copy these files from `firmware/handset/` into the new folder: `platformio.ini`, `CMakeLists.txt`, `sdkconfig.defaults`, `src/CMakeLists.txt`, `src/main.c`.
2. In each copied file, rename `handset` to the device name, and update the board in `platformio.ini` (the dongle and headband use a Seeed XIAO ESP32-S3).
3. Create `src/board.h` for that device's pins.
4. Add the folder to `unify.code-workspace` so PlatformIO detects it.
5. Create `docs/<device>/` for its design notes and test results.

## 5. Automatic checks (CI)

Every pull request and every push to `main` triggers **continuous integration (CI)**: GitHub runs a set of checks on its own computers. The results show at the bottom of your pull request as green ✓ or red ✗. A pull request can't be merged until they're all green.

| Check | What it catches | Run it yourself (from the repo root) |
|---|---|---|
| **Unit tests** | Logic bugs in the shared code | `cd firmware/handset` then `pio test -e native` |
| **Formatting** | Code not laid out per the style guide | `python tools/checks.py format` |
| **clang-tidy** | Likely bugs: uninitialized variables, missing braces, ... | `python tools/checks.py tidy` (run the unit tests once first) |
| **Build \<device\>** | Firmware that doesn't compile, or has warnings | `cd firmware/<device>` then `pio run` |

Run `python tools/checks.py all` before you push to catch problems early. It runs the same checks with the same tool versions as CI.

**When a check fails:**
1. On your pull request, click **Details** next to the red ✗. This opens the log.
2. Scroll to the red step. The error names the file and line.
3. Fix it, commit, and push again. CI reruns automatically.

**The two most common failures:**
- *"Some files are not formatted"*: run `python tools/checks.py format --fix`, then commit.
- *clang-tidy error*: the message ends with the rule name in brackets, e.g. `[cppcoreguidelines-init-variables]`. Searching that name explains it, and [`firmware/.clang-tidy`](../firmware/.clang-tidy) lists which rules we use.

**Adding a new device to CI:** add its folder name to the `device:` list in [`.github/workflows/ci.yml`](../.github/workflows/ci.yml).

## 6. Repo-wide tools

| File | What it does |
|---|---|
| `.github/workflows/ci.yml` | The CI checks above. |
| `tools/checks.py` | Runs the formatting and clang-tidy checks locally, exactly like CI. |
| `firmware/.clang-format` | Code layout. Runs on save in VS Code. |
| `firmware/.clang-tidy` | Static analysis: likely bugs and C++ Core Guidelines checks. |
| `.editorconfig` | Line endings (LF), UTF-8, and indentation for non-C files. |
| `.gitattributes` | Makes git store every text file with LF line endings, on every OS. |
| `unify.code-workspace` | Open this in VS Code. It lists every device project and turns on format-on-save. |
