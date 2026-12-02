# Unify Controller Code Style Guide

**Applies to:** all firmware code in `firmware/`: handset, dongle, headband, and shared components.

| Language | Base standard | Enforced by |
|---|---|---|
| C (C11) | [BARR-C:2018](https://barrgroup.com/embedded-systems/books/embedded-c-coding-standard): Barr Group *Embedded C Coding Standard* | `firmware/.clang-format`, `firmware/.clang-tidy`, `-Wall -Wextra -Werror` |
| C++ | [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines), embedded subset ([section 9](#9-c)) | same tools |

Where we differ from BARR-C is listed in [section 10](#10-deviations-from-barr-c).

New to a term? See the [Glossary](GLOSSARY.md).

The goal is code that a teammate (or a design-review judge) can read once and understand. If a rule gets in the way of that, bring it to the team and change this guide. Don't quietly ignore it.

---

## 1. Why these standards?

| Option | Verdict |
|---|---|
| **BARR-C:2018** ✅ | Written for embedded C. Free. Allman braces, 4-space indent. Its rules exist to *prevent bugs*, not just to look consistent. Designed to work alongside MISRA C. Widely recognized in industry. |
| **C++ Core Guidelines** ✅ | The most widely cited modern C++ guideline set (Stroustrup and Sutter). Free, and checkable with clang-tidy. Too big to adopt whole, so section 9 lists the parts we use. |
| Linux kernel style | K&R braces, 8-wide tabs. Built for the kernel, not microcontrollers. |
| ESP-IDF's own style | Espressif's in-house style; not documented as a general standard. |
| MISRA C:2012 / MISRA C++:2023 | Safety rule sets for automotive and medical work. Paid and very strict, which is overkill here. We borrow their spirit through BARR-C and clang-tidy. |

---

## 2. Formatting is automatic

Layout (braces, indentation, spacing, line length) is handled by **clang-format** using [`firmware/.clang-format`](../firmware/.clang-format). **Don't format by hand.**

- **VS Code:** open `unify.code-workspace`, and C/C++ files format every time you save. `Shift+Alt+F` formats manually.
- **Command line:** `clang-format -i firmware/handset/src/my_file.c`. This needs clang-format 21 or newer; the VS Code C/C++ extension ships one.
- **Only format our code.** Never run it on ESP-IDF or anything under `.pio/`.

What it produces:

```c
static void print_health(const hs_input_stats_t *st)
{
    if (st->missed_cycles || st->timer_timeouts)
    {
        printf("WARNING: input timing problem\n");
    }
}
```

- **Allman braces:** every `{` goes on its own line.
- **Always braces:** even around a one-line `if`. This prevents the classic bug where someone adds a second line and it runs unconditionally.
- **Indentation and width:** 4 spaces, no tabs, 100-character lines.
- **Pointers:** `int *p`, not `int* p`. In `int* a, b;` only `a` is a pointer.

---

## 3. Naming

| Thing | Style | Example |
|---|---|---|
| Functions, variables | `lower_snake_case` | `measure_center()`, `cycle_us` |
| Public functions | module prefix + name | `hs_input_task_start()`, `unify_debounce_update()` |
| C types (struct, enum, typedef) | `lower_snake_case_t` | `hs_input_state_t`, `unify_button_t` |
| C++ classes | `PascalCase` | `ProfileManager` |
| Macros, `#define` constants, enum values | `UPPER_SNAKE_CASE` | `BOARD_PIN_MENU`, `UNIFY_BTN_INDEX_L` |
| File-private (`static`) variables | `s_` prefix | `s_latest`, `s_lock` |
| Constant lookup tables | `k_` prefix | `k_button_names` |
| Kconfig options | `CONFIG_UNIFY_...` | `CONFIG_UNIFY_INPUT_RATE_HZ` |

**Module prefixes.** Every public name starts with its owner's prefix, so you can tell where a function lives just from its name:

| Prefix | Where | Owner |
|---|---|---|
| `unify_` | `firmware/components/`: shared, hardware-independent | team (tell affected owners before merging) |
| `hs_` | `firmware/handset/` | handset |
| `dg_` | `firmware/dongle/` | dongle |
| `hb_` | `firmware/headband/` | headband |
| `BOARD_` | each device's `board.h`: pins and electrical constants | that device |

**Units go in the name** whenever a number has one: `timestamp_us`, `TICK_TIMEOUT_MS`, `INPUT_RATE_HZ`. Mixing up ms and µs is one of the most common embedded bugs.

**Booleans read as yes/no answers:** `pressed`, `stick_calibrated`, `ok`.

**Spelling:** American English in names and comments (`center`, `normalize`, `initialize`).

---

## 4. Types

- Use **fixed-width integers** from `<stdint.h>` (`uint8_t`, `int16_t`, `uint32_t`) for anything stored, sent over the radio, or tied to hardware. A plain `int` is fine for loop counters.
- Use `bool` from `<stdbool.h>` for true/false, never `int`.
- Make anything that never changes `const`, especially lookup tables. `const` tables stay in flash instead of using RAM.
- Use an `enum` for a set of related named values (`unify_button_t`), not a pile of loose `#define`s.
- **Initialize every variable when you declare it.** clang-tidy checks this.

---

## 5. Functions

- **One job per function.** If describing it needs the word "and", split it. Aim for under ~50 lines.
- **Check every error.** ESP-IDF functions return `esp_err_t`; never ignore it.
  - `ESP_ERROR_CHECK(x)`: stops the program with a clear message if `x` fails. Use it only at startup, for things that *must* work.
  - `ESP_RETURN_ON_ERROR(x, TAG, "msg")`: if `x` fails, logs `msg` and returns the error to the caller. It's shorthand for:
    ```c
    esp_err_t err = x;
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "msg");
        return err;
    }
    ```
  - If the check isn't a single `esp_err_t` call, write the plain `if` out. Don't squeeze it into a macro.
- **Return early on errors** instead of nesting `if`s deeper and deeper.
- Mark unused parameters with `(void)param;` so the compiler doesn't warn.

---

## 6. Comments and documentation

- **Every file** starts with a `@file` / `@brief` block saying what it's for. Headers also say anything a caller must know about thread safety or timing.
- **Every function** has a comment:
  - **Public functions:** in the `.h` file, in Doxygen style (a standard comment format, `/** ... */` with tags like `@brief`, that tools can turn into reference pages). Use `@brief`, plus `@param` / `@return` when they aren't obvious.
  - **`static` functions:** a short `/** ... */` above the definition in the `.c` file.
  - **Unit tests:** the name *is* the description: `test_<module>_<expected behavior>`.
- **Inside functions, explain *why*, not *what*.**
  ```c
  /* BAD:  */ count++;                       /* add one to count */
  /* GOOD: */ vTaskDelayUntil(&wake, period); /* keeps the rate steady even if printing is slow */
  ```
- **Cite your sources** for numbers from a datasheet or spec, e.g. `/* ESP32-S3 TRM table 5-3 */`.
- **Delete commented-out code.** Git remembers it.

---

## 7. Embedded rules

These matter more than any formatting rule.

1. **No magic numbers.** Name every constant (`#define`, `enum`, or a Kconfig option) and say where the value came from.
2. **Interrupt handlers (ISRs) do almost nothing.** They wake a task and return; the task does the work. Mark them `IRAM_ATTR`, and never log or block inside one. Example: `on_timer_alarm()` in `hs_input_task.c`.
3. **Protect data shared between tasks.** Use a critical section (`taskENTER_CRITICAL` / `taskEXIT_CRITICAL`) or a FreeRTOS queue. Keep critical sections tiny: copy the data and leave. Comment which task owns each `static` variable.
4. **No `malloc` / `new` after startup.** Allocate everything during init so the device can't run out of memory mid-game.
5. **Never block in a high-priority task.** No `printf` and no long delays in the input task; printing is the telemetry task's job.
6. **Timing-critical work runs on core 1.** Core 0 belongs to the Wi-Fi/ESP-NOW radio.
7. **Fail safe.** On any fault the output is "no input": stick centered, buttons released. Never a stuck key.
8. **Measure what you claim.** Add counters (missed cycles, max cycle time) instead of assuming. Test results in docs say **PASS**, **FAIL** or **NOT RUN**, with the date.
9. **Pin numbers live only in `board.h`.** Driver code says `BOARD_PIN_MENU`, never `GPIO_NUM_47`.
10. **Pure logic goes in `firmware/components/`** with no ESP-IDF includes, so it can be unit tested on a PC (`pio test -e native`).

---

## 8. Files and modules

- A module is a `.h` + `.c` (or `.hpp` + `.cpp`) pair with the same name: `hs_stick.h`, `hs_stick.c`.
  - The header is the public interface: only what other files need.
  - Everything else in the source file is `static`.
- Headers start with `#pragma once`.
- C headers wrap their declarations in `extern "C"` so C++ files can include them.
- **Include order:**
  1. the module's own header first (this proves the header compiles on its own);
  2. standard library `<...>` headers;
  3. all other headers, alphabetically.
- When you add a source file, add it to the `SRCS` list in that folder's `CMakeLists.txt`.

---

## 9. C++

Use C++ where it clearly helps, for example the dongle's per-game profile classes. Plain C is fine everywhere else. Everything in sections 2–8 still applies. On top of that we follow the C++ Core Guidelines, limited to this embedded subset:

**Use:**
- `constexpr` instead of `#define` for constants (type-checked).
- `enum class` instead of plain `enum` (no accidental conversion to int).
- `std::array` instead of C arrays (knows its own size).
- References (`const T &`) for parameters that can never be null.
- `static_assert` for anything that can be checked at compile time.
- RAII ("resource acquisition is initialization": an object grabs a resource when it's created and releases it automatically when it goes out of scope). For example, a small lock guard class that takes a lock in its constructor and releases it in its destructor, so an early `return` can't leave it locked.
- `override` on every overridden virtual function.
- `nullptr`, never `NULL` or `0`, for pointers.

**Avoid:**
- **Exceptions and RTTI** (run-time type information: `throw`, `dynamic_cast`, `typeid`). ESP-IDF disables both by default; keep it that way. They add code size and make timing unpredictable.
- **Heap allocation after startup:** `new`, a `std::vector` that grows, `std::string`, `std::function` with large captures. Same reason as section 7.4.
- **`<iostream>`.** It adds hundreds of KB. Use `printf` / `ESP_LOG*`.
- Deep inheritance trees and heavy template tricks. If a teammate can't follow it, it's too clever.

**Naming:** classes are `PascalCase`; functions, variables and files stay `snake_case`. Private data members end in `_` (`rate_hz_`).

**The C/C++ boundary:** headers shared between devices (`firmware/components/unify_protocol/`) stay **plain C**. C files, C++ files and Arduino sketches can all include a C header, but only C++ can include a C++ header.

**Static analysis:** [`firmware/.clang-tidy`](../firmware/.clang-tidy) turns on the `cppcoreguidelines-*`, `bugprone-*` and `cert-*` checks. Each check we turn off is listed there with the reason. In VS Code, use **C/C++: Run Code Analysis on Active File**.

---

## 10. Deviations from BARR-C

Real teams adopt a standard and document where they differ. Ours:

| # | BARR-C says | We do | Why |
|---|---|---|---|
| D1 | Lines ≤ 80 characters | ≤ 100 | ESP-IDF names are long; at 80, calls wrap into hard-to-read fragments. |
| D2 | Prefix pointers `p_`, booleans `b_`, globals `g_`, handles `h_` | Not used | These clash with ESP-IDF naming, and the editor already shows types. We keep the prefixes that matter: `s_` (file-private state) and `k_` (constant tables). |
| D3 | Prefer functions over function-like macros | ESP-IDF's `ESP_RETURN_ON_ERROR` / `ESP_ERROR_CHECK` are allowed | They are the standard ESP-IDF way to handle errors, and section 5 explains them. |

---

## 11. Before you open a pull request

- [ ] `python tools/checks.py all` passes (formatting and clang-tidy).
- [ ] `pio run` builds with **no warnings** (warnings are errors in our components anyway).
- [ ] `pio test -e native` passes, if you touched `firmware/components/`.

CI runs these checks again on your pull request ([CONTRIBUTING section 5](CONTRIBUTING.md#5-automatic-checks-ci)). The rest of this list is for you (and a reviewer, if you asked for one):
- [ ] Every new function has a comment (section 6).
- [ ] No magic numbers, commented-out code, or stray debug `printf`.
- [ ] The docs for your subsystem match the code, including test results.
- [ ] You can explain every line to a reviewer.
