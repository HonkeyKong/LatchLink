#!/usr/bin/env python3
"""Build the patched ROM and the IPS patch. Needs Ophis on the PATH."""
import hashlib
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
ORIGINAL = HERE / 'unmodified' / 'Marble Madness (USA).nes'
ORIGINAL_SHA1 = 'db009866ecf20cfdce93dca861f5be1f9dfaaf2b'
PATCHED = HERE / 'build' / 'Marble Madness Trackball.nes'
PATCH = HERE / 'Marble Madness Trackball.ips'


def make_ips(old, new):
    out = bytearray(b'PATCH')
    i = 0
    while i < len(new):
        if old[i] == new[i]:
            i += 1
            continue
        end = i + 1
        # Records cost 5 bytes, so carry on over short runs of equal bytes.
        while end < len(new) and old[end:end + 6] != new[end:end + 6]:
            end += 1
        out += i.to_bytes(3, 'big') + (end - i).to_bytes(2, 'big')
        out += new[i:end]
        i = end
    return bytes(out + b'EOF')


def apply_ips(data, patch):
    data = bytearray(data)
    pos = 5
    while patch[pos:] != b'EOF':
        offset = int.from_bytes(patch[pos:pos + 3], 'big')
        size = int.from_bytes(patch[pos + 3:pos + 5], 'big')
        data[offset:offset + size] = patch[pos + 5:pos + 5 + size]
        pos += 5 + size
    return bytes(data)


def main():
    if not ORIGINAL.exists():
        raise SystemExit(f'Copy the original ROM to {ORIGINAL}')
    old = ORIGINAL.read_bytes()
    if hashlib.sha1(old).hexdigest() != ORIGINAL_SHA1:
        raise SystemExit(f'{ORIGINAL.name} is a different version')
    PATCHED.parent.mkdir(exist_ok=True)
    subprocess.run(['ophis', '-o', PATCHED, HERE / 'marble_trackball.oph'],
                   check=True)
    new = PATCHED.read_bytes()
    if len(new) != len(old):
        raise SystemExit('The patched ROM has the wrong size')
    patch = make_ips(old, new)
    if apply_ips(old, patch) != new:
        raise SystemExit('The IPS patch does not reproduce the ROM')
    PATCH.write_bytes(patch)
    print(f'Wrote {PATCHED.name} and {PATCH.name} ({len(patch)} bytes)')


if __name__ == '__main__':
    main()
