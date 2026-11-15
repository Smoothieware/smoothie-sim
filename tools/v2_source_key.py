#!/usr/bin/env python3
"""Identify all firmware and staging inputs used by a version 2 build."""
import hashlib
from pathlib import Path
import sys

source = Path(sys.argv[1]).resolve()
firmware = source / 'Firmware' if (source / 'Firmware').is_dir() else source
roots = [firmware / name for name in ('src', 'Hal', 'RTOS')]
if any(not root.is_dir() for root in roots):
    print('SmoothieV2 source must contain src, Hal and RTOS', file=sys.stderr)
    sys.exit(1)
digest = hashlib.sha256()
for root in roots:
    for path in sorted(p for p in root.rglob('*') if p.is_file()):
        digest.update(path.relative_to(firmware).as_posix().encode() + b'\0')
        digest.update(hashlib.sha256(path.read_bytes()).digest())
for path in (Path(__file__).with_name('stage_v2.py'), Path(__file__).with_name('stage_v2_patch.py')):
    digest.update(hashlib.sha256(path.read_bytes()).digest())
print(digest.hexdigest())
