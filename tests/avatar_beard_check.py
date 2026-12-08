"""Build and run tests/avatar_beard_check.c: the character creator's Mustache and Beard styles (runtime/avatar_beard.c) on a
made-up creator UI object, model controller and head, and the player's own avatar in the field on a made-up game data
record, with a mod folder and a profile folder under build/test. One run per mode of the C file; each mode starts from
empty folders. No game files; the game side is checked in the game
(docs/character-creator-beards.md).

Usage: avatar_beard_check.py
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests' / 'diff'))
from common import MSYS_BIN, compiler  # noqa: E402

MODES = ('main', 'full', 'skip', 'header', 'toolong', 'field')


def main():
    work = ROOT / 'build' / 'test' / 'avatar_beard'
    work.mkdir(parents=True, exist_ok=True)
    exe = work / ('avatar_beard_check.exe' if os.name == 'nt' else 'avatar_beard_check')
    env = dict(os.environ)
    if os.name == 'nt' and MSYS_BIN.exists():
        env['PATH'] = str(MSYS_BIN) + os.pathsep + env.get('PATH', '')
    rt = ROOT / 'runtime'
    subprocess.check_call([compiler(), '-std=gnu11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', str(rt),
                           str(ROOT / 'tests' / 'avatar_beard_check.c'), str(rt / 'avatar_beard.c'), str(rt / 'creator_ui.c'),
                           '-o', str(exe)], env=env)
    failed = 0
    for mode in MODES:
        folder = work / mode
        shutil.rmtree(folder, ignore_errors=True)
        (folder / 'profile').mkdir(parents=True)
        (folder / 'mods' / 'mm').mkdir(parents=True)
        failed |= subprocess.run([str(exe), mode, str(folder)], env=env).returncode != 0
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
