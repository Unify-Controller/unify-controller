#!/usr/bin/env python3
"""
Run the repo's code checks: the same ones CI runs on every pull request.

Usage (from the repo root):
    python tools/checks.py format        check formatting (clang-format)
    python tools/checks.py format --fix  fix formatting in place
    python tools/checks.py tidy          static analysis (clang-tidy)
    python tools/checks.py all           both checks

Before "tidy", run the unit tests once (pio test -e native in
firmware/handset), because that downloads the Unity test library the
tests include.

Which files are checked: our own C/C++ code in firmware/ (never ESP-IDF or
anything under .pio/). The rules live in firmware/.clang-format and
firmware/.clang-tidy; docs/STYLE_GUIDE.md explains them.
"""

import argparse
import glob
import os
import platform
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIRMWARE = os.path.join(REPO, "firmware")

# Include folders for the shared components. Add new ones here.
COMPONENT_INCLUDES = [
    os.path.join(FIRMWARE, "components", "unify_input", "include"),
    os.path.join(FIRMWARE, "components", "unify_protocol", "include"),
]

# Files clang-tidy analyzes: pure-logic code that compiles on a PC.
# Device code (handset/src, ...) needs the ESP-IDF headers, so the compiler's
# -Wall -Wextra -Werror covers it instead.
TIDY_SOURCES = [
    "firmware/components/*/src/*.c",
    "firmware/handset/test/*/*.c",
]

# Where PlatformIO downloads the Unity test library for the handset tests.
UNITY_INCLUDE = os.path.join(FIRMWARE, "handset", ".pio", "libdeps", "native", "Unity", "src")


def find_tool(name):
    """Find clang-format / clang-tidy: first on PATH, then in VS Code's C/C++ extension."""
    found = shutil.which(name)
    if found:
        return found
    pattern = os.path.join(
        os.path.expanduser("~"), ".vscode", "extensions", "ms-vscode.cpptools-*", "LLVM", "bin", name + "*"
    )
    matches = sorted(glob.glob(pattern))
    if matches:
        return matches[-1]
    sys.exit(f"Could not find {name}. Install it (pip install {name}) or the VS Code C/C++ extension.")


def our_source_files():
    """Every .c/.h/.cpp/.hpp file we wrote, skipping build output."""
    files = []
    for ext in ("c", "h", "cpp", "hpp"):
        files += glob.glob(os.path.join(FIRMWARE, "**", "*." + ext), recursive=True)
    return sorted(f for f in files if ".pio" not in f.split(os.sep))


def check_format(fix):
    """Return 0 if every file is formatted (or was fixed), 1 otherwise."""
    clang_format = find_tool("clang-format")
    files = our_source_files()
    if fix:
        subprocess.run([clang_format, "--style=file", "-i", *files], check=True)
        print(f"Formatted {len(files)} files.")
        return 0

    result = subprocess.run([clang_format, "--style=file", "--dry-run", "--Werror", *files])
    if result.returncode != 0:
        print("\nSome files are not formatted. Fix with:  python tools/checks.py format --fix")
        return 1
    print(f"Formatting OK ({len(files)} files).")
    return 0


def windows_system_includes():
    """On Windows, point clang-tidy at the MSYS2 GCC headers (it can't find them alone)."""
    gcc_root = r"C:\msys64\ucrt64"
    gcc_versions = glob.glob(os.path.join(gcc_root, "lib", "gcc", "x86_64-w64-mingw32", "*", "include"))
    if not gcc_versions:
        sys.exit("clang-tidy on Windows needs MSYS2 (C:\\msys64\\ucrt64). See README > Getting started.")
    return [
        "--target=x86_64-w64-windows-gnu",
        "-isystem", gcc_versions[-1],
        "-isystem", os.path.join(gcc_root, "include"),
    ]


def gcc_system_includes():
    """On Linux/macOS, add GCC's own header folder (stdbool.h, stdint.h, ...).

    clang-tidy installed with pip doesn't always ship these headers. If GCC
    isn't installed, rely on clang-tidy finding them itself.
    """
    gcc = shutil.which("gcc")
    if not gcc:
        return []
    path = subprocess.run([gcc, "-print-file-name=include"], capture_output=True, text=True).stdout.strip()
    return ["-isystem", path] if os.path.isdir(path) else []


def check_tidy():
    """Return 0 if clang-tidy finds nothing, 1 otherwise."""
    if not os.path.isdir(UNITY_INCLUDE):
        sys.exit("Unity test library not found. Run the unit tests first:\n"
                 "    cd firmware/handset && pio test -e native")

    clang_tidy = find_tool("clang-tidy")
    files = sorted(f for pattern in TIDY_SOURCES for f in glob.glob(os.path.join(REPO, pattern)))

    compiler_flags = ["-std=c11", "-I", UNITY_INCLUDE]
    for inc in COMPONENT_INCLUDES:
        compiler_flags += ["-I", inc]
    if platform.system() == "Windows":
        compiler_flags += windows_system_includes()
    else:
        compiler_flags += gcc_system_includes()

    # --warnings-as-errors makes any finding fail the check, like the compiler's -Werror.
    cmd = [clang_tidy, "--quiet", "--warnings-as-errors=*", *files, "--", *compiler_flags]
    result = subprocess.run(cmd, cwd=FIRMWARE)
    if result.returncode != 0:
        print("\nclang-tidy found problems (listed above). docs/STYLE_GUIDE.md explains the rules.")
        return 1
    print(f"clang-tidy OK ({len(files)} files).")
    return 0


def main():
    parser = argparse.ArgumentParser(description="Run the repo's code checks (same as CI).")
    parser.add_argument("check", choices=["format", "tidy", "all"])
    parser.add_argument("--fix", action="store_true", help="format: fix files instead of only checking")
    args = parser.parse_args()

    failed = 0
    if args.check in ("format", "all"):
        failed |= check_format(args.fix)
    if args.check in ("tidy", "all"):
        failed |= check_tidy()
    sys.exit(failed)


if __name__ == "__main__":
    main()
