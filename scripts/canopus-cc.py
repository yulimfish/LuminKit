#!/usr/bin/env python3
"""Inject exact LuminKit target macro and section-budget flags for Canopus C builds."""
import os
from pathlib import Path
import subprocess
import sys

TARGET_FLAGS = {
    'xiaomi-band-10-pro-3.101.043': ['-DLUMINKIT_TARGET_P67_043=1'],
    'xiaomi-band-11-4.100.211': ['-DLUMINKIT_TARGET_Q66_211=1'],
    'xiaomi-band-11-4.100.230': ['-DLUMINKIT_TARGET_Q66_230=1'],
    'xiaomi-band-10-3.1.33': ['-DLUMINKIT_TARGET_BAND10_33=1'],
    'xiaomi-band-10-3.1.28': ['-DLUMINKIT_TARGET_BAND10_28=1'],
    'xiaomi-band-9-pro-3.1.190': ['-DLUMINKIT_TARGET_BAND9P_190=1'],
}


def main():
    args = sys.argv[1:]
    targets = {
        Path(arg[2:]).parent.name
        for arg in args
        if arg.startswith('-I') and Path(arg[2:]).name == 'generated'
    }
    if len(targets) != 1 or next(iter(targets)) not in TARGET_FLAGS:
        sys.exit(f'LuminKit requires one supported Canopus target generated include dir (got: {sorted(targets)})')
    target = targets.pop()
    flags = [*TARGET_FLAGS[target]]
    clang = os.environ.get('CLANG', '/opt/homebrew/opt/llvm/bin/clang')
    if not Path(clang).is_file():
        clang = 'clang'
    return subprocess.call([
        clang,
        *flags,
        *args,
        '-fno-function-sections',
        '-fno-data-sections',
    ])


if __name__ == '__main__':
    sys.exit(main())
