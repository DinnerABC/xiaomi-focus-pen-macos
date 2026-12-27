#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Host verification suite for the standalone Xiaomi Pen macOS companion app."""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def main():
    with tempfile.TemporaryDirectory(prefix='xiaomi-pen-host-') as tmp:
        out = Path(tmp)
        common = ('xcrun', '--sdk', 'macosx', 'clang', '-Wall', '-Wextra', '-Werror',
                  '-fsanitize=address,undefined', '-fno-omit-frame-pointer')
        for name, src in (('policy', 'tests/policy.c'), ('dock', 'tests/dock.c'), ('reports', 'tests/reports.c')):
            binary = out / name
            run(*common, '-std=c11', ROOT / src, '-o', binary)
            run(binary)
        native = out / 'native'
        run(*common, '-fobjc-arc', '-framework', 'AppKit', '-framework', 'QuartzCore',
            '-framework', 'CoreBluetooth', '-framework', 'IOKit', '-framework', 'CoreGraphics',
            ROOT / 'tests/native.m', '-o', native)
        run(native)
        dist = out / 'dist'
        run(sys.executable, ROOT / 'scripts/build.py', '--out', dist, '--sign', '-', '--target', 'arm64-apple-macos27.0')
    print('PASS xiaomi-focus-pen-macos host checks')


if __name__ == '__main__':
    main()
