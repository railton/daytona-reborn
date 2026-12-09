#!/usr/bin/env python3
"""The Daytona Builder's source pack: everything a build from a ROM set needs,
as one .tar.xz the builder carries (scripts/make-builder.sh).

  make_source_pack.py OUT.tar.xz [--prebuilt-sdl DIR]

Holds the project's own files (git's tracked and new ones, from the working
tree, without docs/images) and the pinned libraries of extern/ that the game
builds from (SDL 3 with patches/sdl3 applied, Dear ImGui, SoftFloat, ymfm,
the LZMA SDK's C code), their licences included. --prebuilt-sdl adds an
installed static SDL 3 as prebuilt/sdl3-linux-x86_64/ (the Linux builder:
the player's machine then needs no X11 or Wayland development headers).
Nothing derived from a ROM set: it is published with the builder (rules.md 22).
"""

import argparse
import os
import subprocess
import sys
import tarfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# extern/<name>: the parts the game's build reads (CMakeLists.txt; the
# Android build also reads SDL's android-project Java classes).
EXTERN = {
    'sdl3': lambda p: not p.startswith(('test/', 'docs/', 'VisualC', 'Xcode')),
    'imgui': lambda p: not p.startswith(('examples/', 'docs/', 'misc/')),
    'softfloat': lambda p: True,
    'ymfm': lambda p: not p.startswith(('examples/',)),
    'lzma': lambda p: p.startswith(('C/', 'DOC/')) or p in ('README.md',),
}


def git_files(folder):
    out = subprocess.run(['git', '-C', folder, 'ls-files', '-z', '--cached', '--others', '--exclude-standard'],
                         check=True, capture_output=True).stdout
    return [f for f in out.decode('utf-8').split('\0') if f]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--prebuilt-sdl')
    args = ap.parse_args()
    entries = []
    for f in git_files(ROOT):
        if f.startswith(('docs/images/', 'extern/')) or f.endswith(('.mp4', '.mkv')):
            continue
        entries.append((os.path.join(ROOT, f), f))
    for name, keep in EXTERN.items():
        base = os.path.join(ROOT, 'extern', name)
        if not os.path.isdir(base):
            sys.exit(f'make_source_pack: extern/{name} is missing: run scripts/setup.py --no-build first')
        for f in git_files(base):
            if keep(f):
                entries.append((os.path.join(base, f), f'extern/{name}/{f}'))
    if args.prebuilt_sdl:
        for dirpath, _, files in os.walk(args.prebuilt_sdl):
            for f in files:
                full = os.path.join(dirpath, f)
                rel = os.path.relpath(full, args.prebuilt_sdl).replace(os.sep, '/')
                entries.append((full, f'prebuilt/sdl3-linux-x86_64/{rel}'))
    entries = [(a, n) for a, n in entries if os.path.isfile(a)]  # a deleted, not yet committed file
    entries.sort(key=lambda e: e[1])
    # One time for every file, the pack's: never 0 (Ninja reads that as a
    # missing file). A new pack also clears the builder's build folder.
    stamp = int(time.time())
    tmp = args.out + '.part'
    with tarfile.open(tmp, 'w:xz', preset=6, format=tarfile.PAX_FORMAT) as tar:
        for full, name in entries:
            info = tar.gettarinfo(full, arcname=name)
            info.uid = info.gid = 0
            info.uname = info.gname = ''
            info.mtime = stamp
            with open(full, 'rb') as fh:
                tar.addfile(info, fh)
    os.replace(tmp, args.out)
    print(f'{args.out}: {len(entries)} files, {os.path.getsize(args.out) / 1e6:.1f} MB')


if __name__ == '__main__':
    main()
